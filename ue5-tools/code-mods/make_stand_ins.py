"""Bot: Makes the stand-in DLLs the game ships beside its symbol table: one per module in the table, exporting
that module's names, every one of them a stub that ends the process if called. Windows binds a mod against these; the
game's loader repoints the mod's calls at the real functions before any mod code runs.

Each has the name mods import its module by. For an engine module that is the name make_import_libs.py gives it, the
same in every configuration; for any other (the project's and its plugins') UBT builds the import library itself, so it
is the name UBT gives the module's DLL in that configuration."""
import argparse
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor

import msvc
from symbol_table import modular_name, names_by_module, read_engine_modules

STUB_SOURCE = "void UnboundImport(void) { __fastfail(7); }\n"


def build_stub(out_dir):
    source, obj = os.path.join(out_dir, "UnboundImport.c"), os.path.join(out_dir, "UnboundImport.obj")
    with open(source, "w") as file:
        file.write(STUB_SOURCE)
    subprocess.run([msvc.msvc("cl.exe"), "-nologo", "-c", "-GS-", f"-Fo{obj}", source], check=True, capture_output=True,
                   env=dict(os.environ, INCLUDE=msvc.msvc_include_dir()))
    os.remove(source)
    return obj


def stand_in_name(module, engine_modules, configuration):
    return f"UnrealGame-{module}" if module in engine_modules else modular_name(module, configuration)


def build_stand_in(dll_name, names, stub, out_dir):
    definition = os.path.join(out_dir, f"{dll_name}.def")
    with open(definition, "w", encoding="utf-8") as file:
        file.write(f"LIBRARY {dll_name}.dll\nEXPORTS\n")
        file.writelines(f"    {name}=UnboundImport\n" for name in names)
    dll = os.path.join(out_dir, f"{dll_name}.dll")
    result = subprocess.run([msvc.msvc("link.exe"), "-nologo", "-dll", "-noentry", "-machine:x64", f"-def:{definition}", f"-out:{dll}", stub],
                            capture_output=True, text=True)
    for leftover in (definition, dll[:-4] + ".lib", dll[:-4] + ".exp"):
        if os.path.exists(leftover):
            os.remove(leftover)
    if result.returncode != 0:
        raise RuntimeError(f"stand-in {dll_name} failed:\n{result.stdout[-2000:]}")
    return os.path.getsize(dll)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--table", required=True, help="the game's Symbols.tsv")
    parser.add_argument("--engine-modules", required=True, help="the engine-modules list write_symbol_table.py wrote")
    parser.add_argument("--configuration", required=True, choices=["Development", "Shipping"])
    parser.add_argument("--out-dir", required=True)
    args = parser.parse_args()

    os.makedirs(args.out_dir, exist_ok=True)
    stub = build_stub(args.out_dir)
    engine_modules = read_engine_modules(args.engine_modules)
    stand_ins = {stand_in_name(module, engine_modules, args.configuration): names for module, names in names_by_module(args.table).items()}
    with ThreadPoolExecutor() as pool:
        sizes = list(pool.map(lambda item: build_stand_in(item[0], item[1], stub, args.out_dir), stand_ins.items()))
    os.remove(stub)
    print(f"{len(sizes)} stand-in DLLs, {sum(sizes):,} bytes -> {args.out_dir}")


if __name__ == "__main__":
    main()
