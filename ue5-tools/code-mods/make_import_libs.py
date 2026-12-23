"""Bot: Makes the code-mod SDK's engine import libraries from a release's symbol table, so a mod links only
against what that game contains: anything else fails at link time, naming the missing function.

Every engine module gets one, empty when the game contains none of it, since UBT wants a library for each module a
plugin depends on. Each goes where UBT looks for a modular game's library of that module, relative to the engine's
Source folder ("../[Plugins/<plugin>/]Intermediate/Build/Win64/x64/UnrealGame/<Config>/<Module>/"), mirrored under the
SDK folder; the mod build puts <sdk>/Source on the linker's LIB path."""
import argparse
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor

import msvc
from symbol_table import modular_name, names_by_module, read_engine_modules


# Bot: lib.exe and link.exe can't open longer paths, long-path support or not.
MAX_PATH = 260


def library_path(module, root, configuration, sdk_dir):
    return os.path.join(os.path.abspath(sdk_dir), root, "Intermediate", "Build", "Win64", "x64", "UnrealGame", configuration, module,
                        f"{modular_name(module, configuration)}.lib")


def build_import_library(module, root, names, configuration, sdk_dir):
    library = library_path(module, root, configuration, sdk_dir)
    out_dir = os.path.dirname(library)
    os.makedirs(out_dir, exist_ok=True)
    definition = os.path.join(out_dir, f"UnrealGame-{module}.def")
    with open(definition, "w", encoding="utf-8") as file:
        file.write(f"LIBRARY {modular_name(module, configuration)}.dll\nEXPORTS\n")
        file.writelines(f"    {name}\n" for name in names)
    result = subprocess.run([msvc.msvc("lib.exe"), "-nologo", f"-def:{definition}", "-machine:x64", f"-out:{library}"], capture_output=True, text=True)
    os.remove(definition)
    if result.returncode != 0:
        raise RuntimeError(f"import library for {module} failed:\n{result.stdout[-2000:]}")
    exports_file = library[:-4] + ".exp"
    if os.path.exists(exports_file):
        os.remove(exports_file)


def write_game_dlls(modules, configuration, sdk_dir):
    """Bot: The DLL names a mod's links into the game carry, for hide_game_imports.py: there are no such DLLs."""
    with open(os.path.join(sdk_dir, "GameDlls.txt"), "w", encoding="utf-8", newline="\n") as file:
        file.writelines(f"{modular_name(module, configuration)}.dll\n" for module in sorted(modules))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--table", required=True, help="the game's Symbols.tsv")
    parser.add_argument("--engine-modules", required=True, help="the engine-modules list write_symbol_table.py wrote")
    parser.add_argument("--configuration", required=True, choices=["Development", "Shipping"])
    parser.add_argument("--sdk-dir", required=True)
    args = parser.parse_args()

    os.makedirs(os.path.join(args.sdk_dir, "Source"), exist_ok=True)
    names = names_by_module(args.table)
    write_game_dlls(names, args.configuration, args.sdk_dir)
    roots = read_engine_modules(args.engine_modules)
    too_long = {module for module, root in roots.items() if len(library_path(module, root, args.configuration, args.sdk_dir)) + len(".exp") >= MAX_PATH}
    buildable = {module: root for module, root in roots.items() if module not in too_long}
    with ThreadPoolExecutor() as pool:
        list(pool.map(lambda item: build_import_library(item[0], item[1], names.get(item[0], []), args.configuration, args.sdk_dir), buildable.items()))
    print(f"{len(buildable)} {args.configuration} import libraries, {sum(1 for module in buildable if module in names)} with game functions -> {args.sdk_dir}")
    if too_long:
        in_game = sorted(module for module in too_long if module in names)
        print(f"{len(too_long)} skipped, their paths past {MAX_PATH} characters; of those, in the game: {', '.join(in_game) or 'none'}")


if __name__ == "__main__":
    main()
