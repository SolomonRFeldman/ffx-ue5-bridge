"""Bot: Reads the game's symbol table (see write_symbol_table.py) grouped by module."""
from collections import defaultdict


def names_by_module(table_path):
    modules = defaultdict(list)
    with open(table_path, encoding="utf-8") as table:
        for line in table:
            _, module, name = line.rstrip("\n").split("\t", 2)
            modules[module].append(name)
    return modules
