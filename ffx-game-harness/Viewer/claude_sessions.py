# Bot: The Claude Code session behind a harness client. The client names the agent's MCP server process; its parent is
# Claude Code, which keeps a file per running process in ~/.claude/sessions/<pid>.json.
import ctypes
import ctypes.wintypes as wt
import json
import os
import re

SESSIONS_DIR = os.path.expanduser(r"~\.claude\sessions")
AGENT_CLIENT = re.compile(r"^agent pid (\d+) in (.+?)(?: #\d+)?$")
TH32CS_SNAPPROCESS = 2
INVALID_HANDLE_VALUE = wt.HANDLE(-1).value


class ProcessEntry(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD), ("th32ProcessID", wt.DWORD),
                ("th32DefaultHeapID", ctypes.c_size_t), ("th32ModuleID", wt.DWORD), ("cntThreads", wt.DWORD),
                ("th32ParentProcessID", wt.DWORD), ("pcPriClassBase", ctypes.c_long), ("dwFlags", wt.DWORD),
                ("szExeFile", wt.WCHAR * 260)]


kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
kernel32.CreateToolhelp32Snapshot.restype = wt.HANDLE
kernel32.CreateToolhelp32Snapshot.argtypes = [wt.DWORD, wt.DWORD]
kernel32.Process32FirstW.argtypes = [wt.HANDLE, ctypes.POINTER(ProcessEntry)]
kernel32.Process32NextW.argtypes = [wt.HANDLE, ctypes.POINTER(ProcessEntry)]
kernel32.CloseHandle.argtypes = [wt.HANDLE]


def parent_pid(pid):
    snapshot = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0)
    if snapshot == INVALID_HANDLE_VALUE:
        return None
    try:
        entry = ProcessEntry(dwSize=ctypes.sizeof(ProcessEntry))
        found = kernel32.Process32FirstW(snapshot, ctypes.byref(entry))
        while found:
            if entry.th32ProcessID == pid:
                return entry.th32ParentProcessID
            found = kernel32.Process32NextW(snapshot, ctypes.byref(entry))
        return None
    finally:
        kernel32.CloseHandle(snapshot)


# Bot: {id, name} of the client's running Claude Code session, or None once it has exited or for a non-agent client.
def session_of(client):
    match = AGENT_CLIENT.match(client)
    claude_pid = match and parent_pid(int(match.group(1)))
    if not claude_pid:
        return None
    try:
        with open(os.path.join(SESSIONS_DIR, f"{claude_pid}.json"), encoding="utf-8") as session:
            info = json.load(session)
    except (OSError, ValueError):
        return None
    return {"id": info.get("sessionId"), "name": info.get("name")}
