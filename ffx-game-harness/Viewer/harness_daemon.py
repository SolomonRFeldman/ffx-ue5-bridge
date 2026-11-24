# Bot: The harness daemon's status, polled over its pipe as a client that never takes the lease. A daemon that isn't
# running is reported, never started: starting it is the harness's job.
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
                self.publish({"error": "the harness daemon isn't running"})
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
