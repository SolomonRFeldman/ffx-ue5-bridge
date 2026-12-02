"""Bot: Writes the game's symbol table: for every function and global the engine's modules export in a modular build
(read from the editor's DLLs), where it landed in the monolithic game executable (read from its PDB).

Matched by full mangled name, else by qualified name: some exported functions take extra editor-only parameters, so
the game's build of them has a different signature, and every overload of an exported name is taken.

One "<offset hex>\t<module>\t<mangled name>" line each. The game's mod loader binds mods with it; the SDK tools make
the stand-in DLLs and import libraries from it. It also writes the engine-modules list the SDK needs: every engine
module with its folder relative to the engine's, where UBT looks for its import library."""
import argparse
import glob
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor

import msvc

EDITOR_DLL = re.compile(r"^UnrealEditor-(\w+)\.dll$", re.IGNORECASE)


def pdb_publics(pdb_path):
    headers = subprocess.run([msvc.pdbutil(), "dump", "-section-headers", pdb_path], capture_output=True, text=True, check=True).stdout
    section_offsets = [int(match.group(1), 16) for match in re.finditer(r"^\s+([0-9A-F]+) virtual address", headers, re.M)]
    publics = subprocess.run([msvc.pdbutil(), "dump", "-publics", pdb_path], capture_output=True, text=True, errors="replace", check=True).stdout
    offsets, name = {}, None
    for line in publics.splitlines():
        if match := re.search(r"S_PUB32 \[size = \d+\] `(.*)`", line):
            name = match.group(1)
        elif name and (match := re.search(r"addr = (\d+):(\d+)", line)):
            section, offset = int(match.group(1)), int(match.group(2))
            if 1 <= section <= len(section_offsets):
                offsets[name] = section_offsets[section - 1] + offset
            name = None
    return offsets


def qualified_name(mangled):
    """Bot: A Microsoft-mangled C++ name up to the end of its scope ("?Name@Class@@"); a C name as it is."""
    end = mangled.find("@@")
    return mangled[:end + 2] if mangled.startswith("?") and end != -1 else mangled


def editor_modules(export_roots):
    """Bot: Module name -> its editor DLL, first root winning, so the engine's own modules can't be shadowed."""
    modules = {}
    for root in export_roots:
        for path in glob.glob(os.path.join(root, "**", "UnrealEditor-*.dll"), recursive=True):
            if match := EDITOR_DLL.match(os.path.basename(path)):
                modules.setdefault(match.group(1), path)
    return modules


def module_root(editor_dll):
    """Bot: The folder of the engine, or of the plugin, that a module's editor DLL (<root>/Binaries/Win64/x.dll) belongs to."""
    return os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(editor_dll))))


def write_engine_modules(modules, engine_dir, path):
    engine_dir = os.path.abspath(engine_dir)
    rows = []
    for module, dll in sorted(modules.items()):
        root = module_root(dll)
        if os.path.splitdrive(root)[0].lower() == os.path.splitdrive(engine_dir)[0].lower() and os.path.commonpath([root, engine_dir]) == engine_dir:
            rows.append(f"{module}\t{os.path.relpath(root, engine_dir)}\n")
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as file:
        file.writelines(rows)
    return len(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pdb", required=True, help="the monolithic game executable's PDB")
    parser.add_argument("--exports-from", required=True, nargs="+", help="folders holding UnrealEditor-*.dll, searched recursively")
    parser.add_argument("--engine-dir", required=True, help="the engine's Engine folder")
    parser.add_argument("--out", required=True)
    parser.add_argument("--engine-modules-out", required=True, help="the engine-modules list, for make_import_libs.py")
    args = parser.parse_args()

    offsets = pdb_publics(args.pdb)
    modules = editor_modules(args.exports_from)
    with ThreadPoolExecutor() as pool:
        exports = dict(zip(modules, pool.map(msvc.exports_of, modules.values())))

    module_by_name, module_by_qualified_name = {}, {}
    for module, names in sorted(exports.items()):
        for name in names:
            module_by_name.setdefault(name, module)
            module_by_qualified_name.setdefault(qualified_name(name), module)

    rows, linked_modules = [], set()
    for name, offset in sorted(offsets.items()):
        # Bot: Exact names first: overloaded free functions and operators share one qualified name across modules.
        if module := module_by_name.get(name) or module_by_qualified_name.get(qualified_name(name)):
            linked_modules.add(module)
            rows.append(f"{offset:x}\t{module}\t{name}\n")
    if not rows:
        raise SystemExit(f"no exported name matched a public in {args.pdb}; not writing an empty table")
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8", newline="\n") as table:
        table.writelines(rows)
    engine_modules = write_engine_modules(modules, args.engine_dir, args.engine_modules_out)
    print(f"{len(rows)} symbols from {len(linked_modules)} of {len(modules)} modules -> {args.out}; {engine_modules} engine modules listed")


if __name__ == "__main__":
    main()
