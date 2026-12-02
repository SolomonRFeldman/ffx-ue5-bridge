"""Bot: Finds the Visual Studio tools the code-mod scripts run (dumpbin, lib, link, cl, llvm-pdbutil) through vswhere."""
import functools
import os
import re
import subprocess

VSWHERE = os.path.expandvars(r"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe")
EXPORT_ROW = re.compile(r"^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(\S+)")


@functools.cache
def tool(relative_pattern):
    # Bot: Every installed Visual Studio, not just the latest: the Clang tools may be in only one of them.
    found = subprocess.run([VSWHERE, "-products", "*", "-find", relative_pattern],
                           capture_output=True, text=True).stdout.splitlines()
    if not found:
        raise FileNotFoundError(f"vswhere found no {relative_pattern}; install the MSVC and C++ Clang tools")
    return found[0]


def msvc(name):
    return tool(rf"VC\Tools\MSVC\**\bin\Hostx64\x64\{name}")


def msvc_include_dir():
    return os.path.join(os.path.dirname(msvc("cl.exe")), "..", "..", "..", "include")


def pdbutil():
    return tool(r"VC\Tools\Llvm\bin\llvm-pdbutil.exe")


def exports_of(dll_path):
    """Bot: The names a DLL exports by name."""
    listing = subprocess.run([msvc("dumpbin.exe"), "-nologo", "-exports", dll_path], capture_output=True, text=True, errors="replace", check=True).stdout
    return [match.group(1) for line in listing.splitlines() if (match := EXPORT_ROW.match(line))]
