# Bot: Live view of the harness for the user: who holds it and what FFX and UE5 run, the room or battle FFX is in as the
# daemon reports it, and any recent agent's harness calls from the daemon's call journal. The user drives the harness
# from it as one more client (harness_user.py). Serves on localhost, and with --tailscale on this machine's Tailscale address too:
#   python ffx-game-harness/Viewer/harness_viewer.py [--tailscale] [--port N]
# It builds the page in web/ with npm first. From the game folder it serves on the user's port, 8765; from a worktree on
# a free port, so agents' viewers run beside the user's.
import argparse
import json
import mimetypes
import os
import re
import shutil
import socket
import subprocess
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, unquote, urlparse

from call_journal import AgentLog
from checkouts import checkouts, ue5_mods
from harness_daemon import INSTANCE, DaemonGame, DaemonStatus, qualify
from harness_user import UserBusy, UserClient

HERE = os.path.dirname(os.path.abspath(__file__))
WEB_DIR = os.path.join(HERE, "web")
PAGE_DIR = os.path.join(WEB_DIR, "dist")
TAILSCALE_EXE = r"C:\Program Files\Tailscale\tailscale.exe"
USER_PORT = 8765
CAPTURES_URL = "/captures/"
CAPTURE_CACHE = "max-age=31536000, immutable"
# Bot: A header another site's page can't send here without a CORS preflight, which this server never grants, so only
# the viewer's own page drives the harness.
DRIVE_HEADER = "X-Harness-Viewer"
# Bot: The toolbar's calls; the daemon's user-only commands (claim, return, shutdown) and the rest stay off the web.
USER_METHODS = {"wait_for_harness", "release_harness", "start_ffx", "stop_ffx", "start_ue5", "stop_ue5"}


# Bot: The game folder, found the way the harness finds it, so this works from the game folder and its worktrees alike.
def game_dir():
    folder = HERE
    while not os.path.exists(os.path.join(folder, "FFX.exe")):
        parent = os.path.dirname(folder)
        if parent == folder:
            raise SystemExit(f"no FFX.exe above {HERE}; the viewer runs from inside the game folder")
        folder = parent
    return folder


def runs_from_game_folder(game):
    return os.path.samefile(os.path.dirname(os.path.dirname(HERE)), game)


def default_port(game):
    return USER_PORT if runs_from_game_folder(game) else 0


# Bot: npm writes node_modules/.package-lock.json last in a successful install, so a missing one or one older than the
# lockfile (a merge changed it, or an install was cut short) needs a fresh `npm ci`.
def install_outdated():
    installed = os.path.join(WEB_DIR, "node_modules", ".package-lock.json")
    lockfile = os.path.join(WEB_DIR, "package-lock.json")
    return not os.path.exists(installed) or os.path.getmtime(installed) < os.path.getmtime(lockfile)


def build_page():
    npm = shutil.which("npm")
    if npm is None:
        raise SystemExit("npm isn't installed; the viewer's page builds with it")
    steps = ([[npm, "ci"]] if install_outdated() else []) + [[npm, "run", "build"]]
    for step in steps:
        if subprocess.run(step, cwd=WEB_DIR).returncode != 0:
            raise SystemExit(f"building the viewer's page failed at: {' '.join(step[1:])}")


# Bot: A file under folder for a URL path, or None for a path outside it. Backslashes, drives and NULs are refused
# before touching the disk: a decoded \\host\share would have realpath open an SMB connection to that host.
def file_under(folder, url_path):
    relative = url_path.lstrip("/")
    if any(c in relative for c in "\\:\0"):
        return None
    path = os.path.realpath(os.path.join(folder, relative))
    return path if path.startswith(os.path.realpath(folder) + os.sep) and os.path.isfile(path) else None


# Bot: A single "bytes=start-end" range (either end may be missing) as inclusive (start, end), or None to send it all.
def parse_range(header, size):
    match = re.fullmatch(r"bytes=(\d*)-(\d*)", (header or "").strip())
    if not match or match.groups() == ("", ""):
        return None
    first, last = match.groups()
    if first == "":
        return max(0, size - int(last)), size - 1
    return int(first), min(int(last), size - 1) if last else size - 1


class ViewerState:
    """Everything the page shows, gathered for one poll."""

    def __init__(self, daemon, game, agent_log, user):
        self.daemon, self.game, self.agent_log, self.user = daemon, game, agent_log, user

    def gather(self, known_mesh_key, picked_agent, known_calls_key, known_roster_version):
        status = self.daemon.current()
        return {**self.game.current(known_mesh_key),
                "harness": status,
                "agent": self.agent_log.view(status, picked_agent, known_calls_key, known_roster_version),
                "user": self.user.view() if self.user else None}


def handler_for(state, capture_dir, game):
    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def send(self, body, content_type, cache="no-store", status=200):
            self.send_response(status)
            self.send_header("Content-Type", content_type)
            self.send_header("Cache-Control", cache)
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

        def send_json(self, value):
            self.send(json.dumps(value).encode(), "application/json")

        def send_text(self, text, status):
            self.send(text.encode(), "text/plain", status=status)

        def do_GET(self):
            url = urlparse(self.path)
            if url.path == "/checkouts":
                try:
                    return self.send_json({"checkouts": checkouts(game), "mods": ue5_mods(game)})
                except (OSError, ValueError, KeyError) as error:
                    return self.send_text(f"{type(error).__name__}: {error}", 500)
            if url.path == "/state":
                query = {key: values[0] for key, values in parse_qs(url.query).items()}
                try:
                    gathered = state.gather(query.get("mesh", ""), query.get("agent") or None, query.get("calls", ""),
                                            int(query.get("roster", "-1")))
                except Exception as error:
                    return self.send(f"{type(error).__name__}: {error}".encode(), "text/plain", status=500)
                return self.send(json.dumps(gathered).encode(), "application/json")
            # Bot: A capture never changes once written, so the browser keeps it.
            if url.path.startswith(CAPTURES_URL):
                path, cache = file_under(capture_dir, unquote(url.path.removeprefix(CAPTURES_URL))), CAPTURE_CACHE
            else:
                path, cache = file_under(PAGE_DIR, url.path if url.path != "/" else "index.html"), "no-store"
            if path:
                return self.send_file(path, cache)
            self.send_response(404)
            self.end_headers()

        # Bot: /user/call takes {"method", "params"} for the daemon, and /user/capture screenshots beside it; both answer at
        # once, and progress and replies come with /state. 409 while the same kind of call still runs.
        def do_POST(self):
            if self.headers.get(DRIVE_HEADER) != "1" or not self.addressed_to_this_server():
                return self.send_text("only the viewer's page drives the harness", 403)
            if not state.user:
                return self.send_text("this viewer doesn't drive the harness", 404)
            path = urlparse(self.path).path
            if path == "/user/cancel":
                state.user.cancel()
                return self.send_json(None)
            if path == "/user/capture":
                try:
                    state.user.capture()
                except UserBusy as busy:
                    return self.send_text(str(busy), 409)
                return self.send_json(None)
            if path != "/user/call":
                return self.send_text("no such action", 404)
            try:
                request = json.loads(self.rfile.read(int(self.headers.get("Content-Length", "0"))))
                method, params = request["method"], request.get("params") or {}
                if method not in USER_METHODS:
                    return self.send_text(f"the toolbar doesn't call {method}", 403)
                if "checkout" in params and not is_listed_checkout(params["checkout"], game):
                    return self.send_text("the checkout isn't one of the game folder's", 403)
                state.user.begin(method, params)
            except UserBusy as busy:
                return self.send_text(str(busy), 409)
            except (ValueError, KeyError, TypeError) as error:
                return self.send_text(f"bad request: {error}", 400)
            return self.send_json(None)

        # Bot: A page on another site that rebinds its name to this address still sends its own name as Host.
        def addressed_to_this_server(self):
            port = self.server.server_address[1]
            return (self.headers.get("Host") or "").lower() in {f"{name}:{port}" for name in self.server.names}

        # Bot: Browsers fetch videos in byte ranges to seek; a range answer is 206 with the slice and where it sits.
        def send_file(self, path, cache):
            content_type = mimetypes.guess_type(path)[0] or "application/octet-stream"
            size = os.path.getsize(path)
            byte_range = parse_range(self.headers.get("Range"), size)
            if byte_range is None:
                with open(path, "rb") as file:
                    return self.send(file.read(), content_type, cache)
            start, end = byte_range
            if start >= size or end < start:
                self.send_response(416)
                self.send_header("Content-Range", f"bytes */{size}")
                self.end_headers()
                return
            with open(path, "rb") as file:
                file.seek(start)
                body = file.read(end - start + 1)
            self.send_response(206)
            self.send_header("Content-Type", content_type)
            self.send_header("Cache-Control", cache)
            self.send_header("Accept-Ranges", "bytes")
            self.send_header("Content-Range", f"bytes {start}-{start + len(body) - 1}/{size}")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)

    return Handler


def is_listed_checkout(root, game):
    return isinstance(root, str) and any(os.path.normcase(os.path.normpath(root)) == os.path.normcase(c["root"])
                                         for c in checkouts(game))


# Bot: This machine's Tailscale IPv4 address and the names a tailnet browser may reach it by: its MagicDNS name, short
# and full.
def tailscale_names():
    exe = shutil.which("tailscale") or TAILSCALE_EXE
    if not os.path.exists(exe):
        raise SystemExit(f"Tailscale isn't installed ({TAILSCALE_EXE} is missing)")
    result = subprocess.run([exe, "status", "--json"], capture_output=True, text=True)
    me = json.loads(result.stdout).get("Self", {}) if result.returncode == 0 else {}
    address = next((ip for ip in me.get("TailscaleIPs") or [] if "." in ip), None)
    if not address:
        raise SystemExit(f"Tailscale has no IPv4 address; is it connected? {result.stderr.strip()}")
    dns_name = (me.get("DNSName") or "").rstrip(".").lower()
    return address, {address, dns_name, dns_name.split(".")[0]} - {""}


class ViewerServer(ThreadingHTTPServer):
    """An HTTP server that owns its port. On Windows, SO_REUSEADDR (http.server's default) lets a second server bind a
    port already in use, and either one may answer."""

    allow_reuse_address = False

    def server_bind(self):
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()


# Bot: names are the Host values (without the port) the server takes the toolbar's calls under.
def serve(host, names, port, handler):
    try:
        server = ViewerServer((host, port), handler)
        server.names = names
        return server
    except OSError as error:
        raise SystemExit(f"can't serve on {host}:{port} ({error.strerror}); is another viewer running there?")


def main():
    parser = argparse.ArgumentParser(description="Live view of agents driving FFX through ffx-game-harness.")
    parser.add_argument("--tailscale", action="store_true", help="also serve on this machine's Tailscale address")
    parser.add_argument("--port", type=int, help=f"default {USER_PORT} from the game folder, a free one from a worktree")
    args = parser.parse_args()
    hosts = [("127.0.0.1", {"127.0.0.1", "localhost"})] + ([tailscale_names()] if args.tailscale else [])
    game = game_dir()

    run_dir = os.path.join(game, "ffx-game-harness", qualify("run"))
    # Bot: Only the user's viewer (the game folder's) or a test daemon's drives a harness; an agent's viewer from a
    # worktree would otherwise join the real daemon as the user.
    user = UserClient() if INSTANCE or runs_from_game_folder(game) else None
    handler = handler_for(ViewerState(DaemonStatus(), DaemonGame(), AgentLog(run_dir), user),
                          os.path.join(run_dir, "captures"), game)
    # Bot: The ports are taken before the build, so a second viewer on the same port stops before rebuilding the page.
    first = serve(*hosts[0], default_port(game) if args.port is None else args.port, handler)
    port = first.server_address[1]
    servers = [first] + [serve(*host, port, handler) for host in hosts[1:]]
    build_page()
    for server in servers:
        print(f"harness viewer on http://{server.server_address[0]}:{port}", flush=True)
    for server in servers[1:]:
        threading.Thread(target=server.serve_forever, daemon=True).start()
    servers[0].serve_forever()


if __name__ == "__main__":
    main()
