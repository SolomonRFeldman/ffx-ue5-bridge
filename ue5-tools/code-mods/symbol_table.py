"""Bot: Reads what write_symbol_table.py wrote, and names a module's files as UBT does for a modular game."""
from collections import defaultdict


def names_by_module(table_path):
    modules = defaultdict(list)
    with open(table_path, encoding="utf-8") as table:
        for line in table:
            _, module, name = line.rstrip("\n").split("\t", 2)
            modules[module].append(name)
    return modules


def read_engine_modules(path):
    with open(path, encoding="utf-8") as file:
        return dict(line.rstrip("\n").split("\t") for line in file if line.strip())


def modular_name(module, configuration):
    suffix = "" if configuration == "Development" else f"-Win64-{configuration}"
    return f"UnrealGame-{module}{suffix}"
