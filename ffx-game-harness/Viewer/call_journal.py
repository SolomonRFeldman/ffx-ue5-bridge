# Bot: The recent harness calls of each agent, read from the daemon's call journal (ffx-game-harness/run/calls.jsonl,
# a JSON line as each call starts and one as it ends), and which of them holds the lease.
import itertools
import json
import os
import threading
import time
from collections import OrderedDict

import claude_sessions

JOURNAL = "calls.jsonl"
PREVIOUS_JOURNAL = "calls.1.jsonl"
STARTUP_TAIL_BYTES = 4 << 20
CALLS_PER_CLIENT = 60
CLIENTS_KEPT = 20
SESSION_RECHECK_SECONDS = 3


class JournalTail:
    """New whole lines of the journal since the last read, following it across the daemon's rotation."""

    def __init__(self, run_dir):
        self.path = os.path.join(run_dir, JOURNAL)
        self.previous_path = os.path.join(run_dir, PREVIOUS_JOURNAL)
        self.identity, self.offset, self.pending, self.skip_fragment = None, 0, b"", False

    def new_lines(self):
        identity = file_identity(self.path)
        if identity is None:
            return []
        data = b""
        if identity != self.identity:
            if self.identity is None:
                self.offset = max(0, os.path.getsize(self.path) - STARTUP_TAIL_BYTES)
                self.skip_fragment = self.offset > 0
            else:
                if file_identity(self.previous_path) == self.identity:
                    data = read_from(self.previous_path, self.offset)
                else:
                    self.pending = b""
                self.offset = 0
            self.identity = identity
        chunk = read_from(self.path, self.offset)
        self.offset += len(chunk)
        lines = (self.pending + data + chunk).split(b"\n")
        self.pending = lines.pop()
        if self.skip_fragment and lines:
            lines.pop(0)
            self.skip_fragment = False
        return [line for line in lines if line.strip()]


def file_identity(path):
    try:
        stat = os.stat(path)
    except OSError:
        return None
    return stat.st_ino or stat.st_ctime_ns


def read_from(path, offset):
    with open(path, "rb") as journal:
        journal.seek(offset)
        return journal.read()


# Bot: The methods whose result grants the lease; acquire is the name daemons before the tool catalog used.
GRANTING = {"acquire", "acquire_harness", "wait_for_harness"}


# Bot: A denied acquire is replaced by the next, keeping only the latest.
def is_denied_acquire(call):
    return call["method"] in GRANTING and call["done"] and call.get("ok") and not (call.get("result") or {}).get("granted")


class ClientCalls:
    """One client's recent calls, the checkout it last named, how many calls it made, and when it was first and last seen.
    stamp changes whenever its calls do."""

    def __init__(self, first_time):
        self.calls = OrderedDict()
        self.first_time = self.last_time = first_time
        self.checkout = None
        self.made = 0
        self.stamp = 0

    def newest(self):
        return next(reversed(self.calls.values()), None)


class JournalCalls:
    """Recent calls of each client in the journal, and the last lease the journal saw granted."""

    def __init__(self, run_dir):
        self.tail = JournalTail(run_dir)
        self.by_client = OrderedDict()
        self.last_granted = None, None
        # Bot: Starts from the clock so a page still open from before a viewer restart can't hold a matching stamp.
        self.stamps = itertools.count(int(time.time() * 1000))

    def poll(self):
        for line in self.tail.new_lines():
            try:
                entry = json.loads(line)
            except ValueError:
                continue
            self.take(entry)

    def take(self, entry):
        client, event = entry.get("client"), entry.get("event")
        known = self.by_client.get(client)
        if not client or event not in ("start", "end") or event == "end" and (known is None or entry.get("id") not in known.calls):
            return
        if known is None:
            known = self.by_client[client] = ClientCalls(entry["time"])
        self.by_client.move_to_end(client)
        calls = known.calls
        if event == "start":
            newest = known.newest()
            if entry["method"] in GRANTING and newest and is_denied_acquire(newest):
                calls.popitem()
            else:
                known.made += 1
            calls[entry["id"]] = {"id": entry["id"], "method": entry["method"], "params": entry.get("params"),
                                  "time": entry["time"], "checkout": entry.get("checkout"), "done": False}
            known.checkout = entry.get("checkout") or known.checkout
        else:
            calls[entry["id"]].update(done=True, ok=entry.get("ok"), result=entry.get("result"),
                                      error=entry.get("error"), ms=entry.get("ms"))
            result = entry.get("result") or {}
            if entry.get("method") in GRANTING and result.get("granted") and result.get("holder") == client:
                self.last_granted = client, result.get("checkout")
        known.last_time = entry["time"]
        known.stamp = next(self.stamps)
        while len(calls) > CALLS_PER_CLIENT:
            calls.popitem(last=False)
        while len(self.by_client) > CLIENTS_KEPT:
            self.by_client.popitem(last=False)

    # Bot: Copies, so a page's reply is serialized while another poll fills in a call's reply.
    def calls_of(self, client):
        known = self.by_client.get(client)
        return [dict(call) for call in known.calls.values()] if known else []

    def stamp_of(self, client):
        known = self.by_client.get(client)
        return known.stamp if known else 0


# Bot: "waiting" while its newest call waits for the lease, "running" while another runs, None when it's idle. A client
# waits for each reply, so only its newest call, made to the daemon still running, can be in progress; any other without
# a reply was cut off.
def activity(known, daemon_pid):
    newest = known.newest()
    if daemon_pid is None or newest is None or newest["done"] or not newest["id"].startswith(f"{daemon_pid}-"):
        return None
    return "waiting" if newest["method"] in GRANTING else "running"


class AgentLog:
    """Every agent the journal saw lately, which one holds the harness lease (or last held it), and the calls of the one a
    page shows: the agent it picked, or else the holder."""

    def __init__(self, run_dir):
        self.journal = JournalCalls(run_dir)
        self.lock = threading.Lock()
        self.holder, self.checkout = None, None
        self.sessions, self.sessions_checked = {}, 0.0
        self.roster, self.roster_version = None, int(time.time() * 1000)

    def view(self, status, picked, known_calls, known_roster):
        with self.lock:
            self.journal.poll()
            lease = status.get("lease")
            holder, checkout = (lease["client"], lease["checkout"]["root"]) if lease else self.journal.last_granted
            clients = list(self.journal.by_client)
            if holder != self.holder or set(clients) - set(self.sessions) \
                    or time.monotonic() - self.sessions_checked > SESSION_RECHECK_SECONDS:
                self.sessions = claude_sessions.sessions_of(clients + ([holder] if holder else []))
                self.sessions_checked = time.monotonic()
            self.holder, self.checkout = holder, checkout
            self.refresh_roster(status.get("daemon_pid"), clients)

            shown = picked or holder
            calls_key = f"{self.journal.stamp_of(shown)}|{shown or ''}"
            view = {"holder": holder, "checkout": checkout, "holds_lease": lease is not None,
                    "session": self.sessions.get(holder), "shown": shown, "calls_key": calls_key,
                    "roster_version": self.roster_version}
            if known_calls != calls_key:
                view["calls"] = self.journal.calls_of(shown) if shown else []
            if known_roster != self.roster_version:
                view["roster"] = self.roster
            return view

    # Bot: Newest first.
    def refresh_roster(self, daemon_pid, clients):
        roster = [self.roster_entry(client, daemon_pid) for client in reversed(clients)]
        if roster != self.roster:
            self.roster = roster
            self.roster_version += 1

    def roster_entry(self, client, daemon_pid):
        known = self.journal.by_client[client]
        return {"client": client, "first_time": known.first_time, "last_time": known.last_time,
                "checkout": self.checkout if client == self.holder and self.checkout else known.checkout,
                "calls": known.made, "activity": activity(known, daemon_pid), "session": self.sessions.get(client)}
