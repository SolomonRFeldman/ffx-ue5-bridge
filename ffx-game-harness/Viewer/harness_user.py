# Bot: The user at the viewer as one more harness client, "user viewer": the same lease, line and calls as an agent's.
# A standing connection keeps the client connected between calls, so its lease outlives each call's pipe, as an MCP
# server's does; the viewer stopping ends it. Calls go one at a time, each on its own pipe, and a waiting one can be
# cancelled. A capture runs beside them, so the user can screenshot while waiting in line. Like an agent's MCP server,
# it starts the daemon when none answers.
import os
import subprocess
import threading
import time
from datetime import datetime, timezone

from harness_daemon import NOT_RUNNING, DaemonConnection, DaemonRefused, DaemonRestarting

CLIENT = "user viewer"
HERE = os.path.dirname(os.path.abspath(__file__))
DAEMON_EXE = os.path.join(os.path.dirname(HERE), "bin", "Release", "net10.0-windows", "ffx-game-harness.exe")
RECONNECT_SECONDS = 0.25
ABSENT_RETRY_SECONDS = 2.0
RESTART_RETRY_SECONDS = 0.25
DAEMON_START_SECONDS = 10.0
ERROR_PIPE_BUSY = 231


class UserBusy(Exception):
    """A call of the user's is still running."""


class DaemonAbsent(Exception):
    """No daemon answers, and none could be started."""


class UserClient:

    def __init__(self):
        self.lock = threading.Lock()
        self.running = None
        self.cancelled = threading.Event()
        self.capturing, self.last_capture = False, None
        self.standing, self.retry_standing = threading.Event(), threading.Event()
        threading.Thread(target=self.stay_connected, daemon=True).start()

    def view(self):
        with self.lock:
            return {"client": CLIENT, "running": self.running, "capturing": self.capturing, "capture": self.last_capture}

    def begin(self, method, params):
        with self.lock:
            if self.running:
                raise UserBusy(f"{self.running['method']} is still running")
            self.running = {"method": method, "params": params, "since": datetime.now(timezone.utc).isoformat()}
            self.cancelled.clear()
        threading.Thread(target=self.run, args=(method, params), daemon=True).start()

    def capture(self):
        with self.lock:
            if self.capturing:
                raise UserBusy("a capture is still running")
            self.capturing = True
        threading.Thread(target=self.run_capture, daemon=True).start()

    # Bot: A screenshot minutes late is no use, so a capture reports a pending restart rather than waiting it out.
    def run_capture(self):
        try:
            result, error = self.call_once("capture", {}), None
        except (DaemonRefused, DaemonRestarting, DaemonAbsent, OSError, ValueError) as failure:
            result, error = None, str(failure)
        with self.lock:
            self.capturing = False
            self.last_capture = {"result": result, "error": error, "time": datetime.now(timezone.utc).isoformat()}

    def cancel(self):
        self.cancelled.set()

    # Bot: The daemon's call journal shows how a call went; only a daemon that never got it leaves a line here.
    def run(self, method, params):
        try:
            self.call(method, params)
        except DaemonRefused:
            pass
        except (DaemonAbsent, OSError, ValueError) as failure:
            print(f"user viewer: {method} never reached the harness daemon ({failure})", flush=True)
        finally:
            with self.lock:
                self.running = None

    def call(self, method, params):
        while True:
            try:
                return self.call_once(method, params, self.cancelled)
            # Bot: A pending restart can wait minutes on others' calls, so Cancel ends the retries.
            except DaemonRestarting:
                if self.cancelled.wait(RESTART_RETRY_SECONDS):
                    return None

    def call_once(self, method, params, cancelled=None):
        connection = connect()
        try:
            self.await_standing()
            return connection.call(method, params, cancelled)
        finally:
            connection.close()

    # Bot: A lease lives while any of its client's pipes is open, so a call that takes one must not close its pipe before
    # the standing connection holds it, as when the call has just started the daemon.
    def await_standing(self):
        if self.standing.is_set():
            return
        self.retry_standing.set()
        if not self.standing.wait(DAEMON_START_SECONDS):
            raise DaemonAbsent(f"the viewer's own connection to the harness daemon didn't come up within {DAEMON_START_SECONDS:.0f}s")

    def stay_connected(self):
        while True:
            try:
                connection = DaemonConnection(CLIENT)
            except (OSError, DaemonRefused):
                self.retry_standing.wait(ABSENT_RETRY_SECONDS)
                self.retry_standing.clear()
                continue
            self.standing.set()
            try:
                connection.next_line(lambda: False)
            except OSError:
                pass
            finally:
                self.standing.clear()
                connection.close()
            time.sleep(RECONNECT_SECONDS)


# Bot: No pipe means no daemon, so one is started; a busy pipe is a daemon between listening instances.
def connect():
    deadline, started = time.monotonic() + DAEMON_START_SECONDS, False
    while True:
        try:
            return DaemonConnection(CLIENT)
        except FileNotFoundError:
            if not started:
                start_daemon()
                started = True
        except OSError as error:
            if error.winerror != ERROR_PIPE_BUSY:
                raise
        if time.monotonic() > deadline:
            raise DaemonAbsent(f"{NOT_RUNNING}, and {DAEMON_EXE} didn't start it within {DAEMON_START_SECONDS:.0f}s" if started
                               else f"the harness daemon's pipe stayed busy for {DAEMON_START_SECONDS:.0f}s")
        time.sleep(RECONNECT_SECONDS)


# Bot: Detached and with no handles of the viewer's, so the daemon outlives it, as the MCP server starts it.
def start_daemon():
    if not os.path.exists(DAEMON_EXE):
        raise DaemonAbsent(f"{NOT_RUNNING}, and there's no {DAEMON_EXE} to start; build ffx-game-harness first")
    subprocess.Popen([DAEMON_EXE, "daemon"], close_fds=True, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL, creationflags=subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP)
