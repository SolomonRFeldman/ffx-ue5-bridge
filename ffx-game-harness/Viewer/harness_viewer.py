# Bot: Live view of the harness for the user: who holds it and what FFX and UE5 run, the room's walkmesh, exits and
# player as the mod publishes them, and the lease holder's harness calls from the daemon's call journal. Read-only. Serves on
# localhost, and with --tailscale on this machine's Tailscale address too:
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

import ffx_sections
from call_journal import AgentLog
from harness_daemon import DaemonStatus, qualify

HERE = os.path.dirname(os.path.abspath(__file__))
WEB_DIR = os.path.join(HERE, "web")
PAGE_DIR = os.path.join(WEB_DIR, "dist")
TAILSCALE_EXE = r"C:\Program Files\Tailscale\tailscale.exe"
USER_PORT = 8765
LAYOUT_SOURCE = ("fahrenheit", "mods", "ffx-ue5", "src", "GameHarness", "GameHarnessLayout.cs")
CAPTURES_URL = "/captures/"
CAPTURE_CACHE = "max-age=31536000, immutable"


# Bot: The game folder, found the way the harness finds it, so this works from the game folder and its worktrees alike.
def game_dir():
    folder = HERE
    while not os.path.exists(os.path.join(folder, "FFX.exe")):
        parent = os.path.dirname(folder)
        if parent == folder:
            raise SystemExit(f"no FFX.exe above {HERE}; the viewer runs from inside the game folder")
        folder = parent
    return folder


def default_port(game):
    checkout = os.path.dirname(os.path.dirname(HERE))
    return USER_PORT if os.path.samefile(checkout, game) else 0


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


def check_layouts():
    layout_source = os.path.join(os.path.dirname(os.path.dirname(HERE)), *LAYOUT_SOURCE)
    mismatches = ffx_sections.layout_mismatches(layout_source)
    if mismatches:
        raise SystemExit("ffx_sections.py is behind the mod's GameHarnessLayout.cs:\n  " + "\n  ".join(mismatches))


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

    def __init__(self, daemon, agent_log):
        self.daemon, self.agent_log = daemon, agent_log

    def gather(self, known_mesh_key, known_calls_version):
        snapshot = ffx_sections.read_snapshot()
        status = self.daemon.current()
        return {"snapshot": snapshot,
                "harness": status,
                "room": ffx_sections.read_room(snapshot, known_mesh_key),
                "agent": self.agent_log.view(status, known_calls_version)}


def handler_for(state, capture_dir):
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

        def do_GET(self):
            url = urlparse(self.path)
            if url.path == "/state":
                query = parse_qs(url.query)
                try:
                    gathered = state.gather(query.get("mesh", [""])[0], int(query.get("calls", ["-1"])[0]))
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


def tailscale_address():
    exe = shutil.which("tailscale") or TAILSCALE_EXE
    if not os.path.exists(exe):
        raise SystemExit(f"Tailscale isn't installed ({TAILSCALE_EXE} is missing)")
    result = subprocess.run([exe, "ip", "-4"], capture_output=True, text=True)
    if result.returncode != 0 or not result.stdout.strip():
        raise SystemExit(f"Tailscale has no IPv4 address; is it connected? {result.stderr.strip()}")
    return result.stdout.split()[0]


class ViewerServer(ThreadingHTTPServer):
    """An HTTP server that owns its port. On Windows, SO_REUSEADDR (http.server's default) lets a second server bind a
    port already in use, and either one may answer."""

    allow_reuse_address = False

    def server_bind(self):
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        super().server_bind()


def serve(host, port, handler):
    try:
        return ViewerServer((host, port), handler)
    except OSError as error:
        raise SystemExit(f"can't serve on {host}:{port} ({error.strerror}); is another viewer running there?")


def main():
    parser = argparse.ArgumentParser(description="Live view of agents driving FFX through ffx-game-harness.")
    parser.add_argument("--tailscale", action="store_true", help="also serve on this machine's Tailscale address")
    parser.add_argument("--port", type=int, help=f"default {USER_PORT} from the game folder, a free one from a worktree")
    args = parser.parse_args()
    hosts = ["127.0.0.1"] + ([tailscale_address()] if args.tailscale else [])
    game = game_dir()
    check_layouts()

    run_dir = os.path.join(game, "ffx-game-harness", qualify("run"))
    handler = handler_for(ViewerState(DaemonStatus(), AgentLog(run_dir)), os.path.join(run_dir, "captures"))
    # Bot: The ports are taken before the build, so a second viewer on the same port stops before rebuilding the page.
    first = serve(hosts[0], default_port(game) if args.port is None else args.port, handler)
    port = first.server_address[1]
    servers = [first] + [serve(host, port, handler) for host in hosts[1:]]
    build_page()
    for server in servers:
        print(f"harness viewer on http://{server.server_address[0]}:{port}", flush=True)
    for server in servers[1:]:
        threading.Thread(target=server.serve_forever, daemon=True).start()
    servers[0].serve_forever()


if __name__ == "__main__":
    main()
