# Bot: The harness calls of the agent driving FFX, or the last one to, read from the daemon's call journal
# (ffx-game-harness/run/calls.jsonl, a JSON line as each call starts and one as it ends).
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


class JournalCalls:
    """Recent calls of each client in the journal, and the last lease the journal saw granted."""

    def __init__(self, run_dir):
        self.tail = JournalTail(run_dir)
        self.by_client = OrderedDict()
        self.last_granted = None, None

    # Bot: The clients whose calls changed.
    def poll(self):
        changed = set()
        for line in self.tail.new_lines():
            try:
                entry = json.loads(line)
            except ValueError:
                continue
            if self.take(entry):
                changed.add(entry["client"])
        return changed

    def take(self, entry):
        client = entry.get("client")
        if not client:
            return False
        calls = self.by_client.setdefault(client, OrderedDict())
        self.by_client.move_to_end(client)
        if entry.get("event") == "start":
            if entry["method"] in GRANTING and calls and is_denied_acquire(next(reversed(calls.values()))):
                calls.popitem()
            calls[entry["id"]] = {"id": entry["id"], "method": entry["method"], "params": entry.get("params"),
                                  "time": entry["time"], "checkout": entry.get("checkout"), "done": False}
        elif entry.get("event") == "end" and entry.get("id") in calls:
            calls[entry["id"]].update(done=True, ok=entry.get("ok"), result=entry.get("result"),
                                      error=entry.get("error"), ms=entry.get("ms"))
            result = entry.get("result") or {}
            if entry.get("method") in GRANTING and result.get("granted") and result.get("holder") == client:
                self.last_granted = client, result.get("checkout")
        else:
            return False
        while len(calls) > CALLS_PER_CLIENT:
            calls.popitem(last=False)
        while len(self.by_client) > CLIENTS_KEPT:
            self.by_client.popitem(last=False)
        return True

    # Bot: Copies, so a page's reply is serialized while another poll fills in a call's reply.
    def calls_of(self, client):
        return [dict(call) for call in self.by_client.get(client, {}).values()]


class AgentLog:
    """Follows the agent holding the harness lease, or the last one to hold it, and its calls."""

    def __init__(self, run_dir):
        self.journal = JournalCalls(run_dir)
        self.lock = threading.Lock()
        self.holder, self.checkout, self.session, self.session_checked = None, None, None, 0.0
        # Bot: Starts from the clock so a page still open from before a viewer restart can't hold a matching version.
        self.version = int(time.time() * 1000)

    def view(self, status, known_version):
        with self.lock:
            changed = self.journal.poll()
            lease = status.get("lease")
            holder, checkout = (lease["client"], lease["checkout"]["root"]) if lease else self.journal.last_granted
            moved = (holder, checkout) != (self.holder, self.checkout)
            if moved or time.monotonic() - self.session_checked > SESSION_RECHECK_SECONDS:
                self.session = claude_sessions.session_of(holder) if holder else None
                self.session_checked = time.monotonic()
            if moved or holder in changed:
                self.version += 1
            self.holder, self.checkout = holder, checkout
            view = {"version": self.version, "holder": self.holder, "checkout": self.checkout,
                    "holds_lease": lease is not None, "session": self.session}
            if self.version != known_version:
                view["calls"] = self.journal.calls_of(self.holder) if self.holder else []
            return view
