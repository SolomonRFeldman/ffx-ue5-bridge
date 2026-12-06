# Bot: The harness daemon's status and its feed of the game, read over its pipe as a client that never takes the lease.
# A daemon that isn't running is reported, never started: starting it is the harness's job.
import _winapi
import json
import os
import threading
import time

# Bot: FFX_GAME_HARNESS_INSTANCE names a test daemon beside the real one, with its own pipe and run folder.
INSTANCE = os.environ.get("FFX_GAME_HARNESS_INSTANCE") or None


def qualify(name):
    return f"{name}-{INSTANCE}" if INSTANCE else name


PIPE_PATH = "\\\\.\\pipe\\" + qualify("ffx-game-harness")
CLIENT_NAME = "viewer"
POLL_SECONDS = 1.0
RETRY_SECONDS = 2.0
GAME_FRESH_SECONDS = 0.1
NOT_RUNNING = "the harness daemon isn't running"
INTERRUPT_CHECK_MS = 100
WAIT_TIMEOUT = 0x102


class DaemonRefused(Exception):
    """The daemon is up and answered a call with an error."""


class DaemonRestarting(Exception):
    """The daemon is moving onto a new build and didn't run the call; send it again on a new connection."""


class DaemonConnection:
    """One pipe to the daemon as a named client. Overlapped, so a call waiting for its reply can still send the cancel
    that ends it."""

    def __init__(self, client=CLIENT_NAME):
        self.handle = _winapi.CreateFile(PIPE_PATH, _winapi.GENERIC_READ | _winapi.GENERIC_WRITE, 0, _winapi.NULL,
                                         _winapi.OPEN_EXISTING, _winapi.FILE_FLAG_OVERLAPPED, _winapi.NULL)
        self.pending = b""
        try:
            self.call("hello", {"client": client})
        except BaseException:
            self.close()
            raise

    # Bot: Setting cancelled sends the daemon a cancel, which ends the call and is answered on its own line after it.
    def call(self, method, params=None, cancelled=None):
        self.send({"method": method, "params": params})
        reply, cancel_sent = None, False
        while reply is None:
            reply = self.next_line(lambda: cancelled is not None and cancelled.is_set() and not cancel_sent)
            if reply is None:
                self.send({"method": "cancel", "params": None})
                cancel_sent = True
        if cancel_sent:
            self.next_line(lambda: False)
        reply = json.loads(reply)
        if reply.get("restarting"):
            raise DaemonRestarting(reply.get("error"))
        if not reply.get("ok"):
            raise DaemonRefused(reply.get("error") or f"{method} failed")
        return reply.get("result")

    def send(self, request):
        overlapped, _ = _winapi.WriteFile(self.handle, (json.dumps(request) + "\n").encode(), overlapped=True)
        overlapped.GetOverlappedResult(True)

    # Bot: None as soon as interrupt() turns true while the line hasn't come.
    def next_line(self, interrupt):
        while b"\n" not in self.pending:
            overlapped, _ = _winapi.ReadFile(self.handle, 65536, overlapped=True)
            try:
                while _winapi.WaitForSingleObject(overlapped.event, INTERRUPT_CHECK_MS) == WAIT_TIMEOUT:
                    if interrupt():
                        overlapped.cancel()
                        overlapped.GetOverlappedResult(True)
                        self.pending += overlapped.getbuffer() or b""
                        return None
                read, _ = overlapped.GetOverlappedResult(True)
            except BaseException:
                overlapped.cancel()
                raise
            if read == 0:
                raise OSError("the daemon closed the pipe")
            self.pending += overlapped.getbuffer()
        line, self.pending = self.pending.split(b"\n", 1)
        return line

    def close(self):
        _winapi.CloseHandle(self.handle)


class DaemonGame:
    """The game as the daemon's watch call reports it, asked for when a page polls and shared between pages."""

    def __init__(self):
        self.lock = threading.Lock()
        self.connection, self.retry_at = None, 0.0
        self.latest, self.asked_at = None, 0.0
        self.mesh_key, self.mesh = None, None

    # Bot: The walkmesh comes along only when it isn't the one the page has.
    def current(self, known_mesh_key):
        with self.lock:
            if self.latest is None or time.monotonic() - self.asked_at >= GAME_FRESH_SECONDS:
                self.latest, self.asked_at = self.ask(), time.monotonic()
            room = self.latest["room"]
            mesh = self.mesh if room["mesh_key"] and room["mesh_key"] != known_mesh_key else None
            return {**self.latest, "room": {**room, "mesh": mesh}}

    def ask(self):
        if self.connection is None and time.monotonic() < self.retry_at:
            return self.latest
        try:
            if self.connection is None:
                self.connection = DaemonConnection()
            game = self.connection.call("watch", {"mesh_key": self.mesh_key})
        except DaemonRefused as refusal:
            return unseen(f"the harness daemon refused the viewer ({refusal})")
        except (OSError, ValueError):
            self.drop()
            return unseen(NOT_RUNNING)
        room = game["room"]
        if room["mesh"] is not None or room["mesh_key"] is None:
            self.mesh_key, self.mesh = room["mesh_key"], room["mesh"]
        return game

    def drop(self):
        if self.connection is not None:
            self.connection.close()
        self.connection, self.retry_at = None, time.monotonic() + RETRY_SECONDS


def unseen(reason):
    return {"snapshot": {"error": reason}, "battle": None,
            "room": {"mesh_key": None, "mesh_status": reason, "mesh": None, "exits": []}}


class DaemonStatus:

    def __init__(self):
        self.lock = threading.Lock()
        self.latest = {"error": "not asked yet"}
        threading.Thread(target=self.run, daemon=True).start()

    def current(self):
        with self.lock:
            return self.latest

    def publish(self, status):
        with self.lock:
            self.latest = status

    def run(self):
        while True:
            try:
                connection = DaemonConnection()
            except OSError:
                self.publish({"error": NOT_RUNNING})
                time.sleep(RETRY_SECONDS)
                continue
            except DaemonRefused as refusal:
                self.publish({"error": f"the harness daemon refused the viewer ({refusal})"})
                time.sleep(RETRY_SECONDS)
                continue
            try:
                while True:
                    try:
                        status = connection.call("status")
                        status.pop("ffx", None)
                    except DaemonRefused as refusal:
                        status = {"error": f"the harness daemon's status failed ({refusal})"}
                    self.publish(status)
                    time.sleep(POLL_SECONDS)
            except (OSError, ValueError) as failure:
                self.publish({"error": f"lost the harness daemon ({failure})"})
                connection.close()
                time.sleep(RETRY_SECONDS)
