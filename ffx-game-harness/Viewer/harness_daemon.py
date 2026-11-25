# Bot: The harness daemon's status and its feed of the game, read over its pipe as a client that never takes the lease.
# A daemon that isn't running is reported, never started: starting it is the harness's job.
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


class DaemonRefused(Exception):
    """The daemon is up and answered a call with an error."""


class DaemonConnection:

    def __init__(self):
        self.pipe = open(PIPE_PATH, "r+b", buffering=0)
        self.pending = b""
        try:
            self.call("hello", {"client": CLIENT_NAME})
        except BaseException:
            self.pipe.close()
            raise

    def call(self, method, params=None):
        self.pipe.write((json.dumps({"method": method, "params": params}) + "\n").encode())
        while b"\n" not in self.pending:
            chunk = self.pipe.read(65536)
            if not chunk:
                raise OSError("the daemon closed the pipe")
            self.pending += chunk
        line, self.pending = self.pending.split(b"\n", 1)
        reply = json.loads(line)
        if not reply.get("ok"):
            raise DaemonRefused(reply.get("error") or f"{method} failed")
        return reply.get("result")

    def close(self):
        self.pipe.close()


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
