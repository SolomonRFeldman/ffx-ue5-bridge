"""Generates the field effect definition table from every room's and battle map's fp section.

A field effect replacement names a definition key (see fp_effect_definitions.py); the mod needs, for
the room or battle map it is in, the definition key of each fp entry, so it can tell which entries a rule covers.
Levels are keyed by FFX's own level name ("map/bsil/bsil05", "btlmap/bsil/bsil05_a"), the scene key the
ReplacementMap uses.

Emits:
    src/Effects/FfxFieldEffectDefinitions.g.cs

Usage:
    python generate_field_effect_table.py [--game-root <dir>]
"""

import argparse
import os

from ffx_shader_tables import MOD, banner
from fp_effect_definitions import (
    BehaviourCatalogue, DefinitionIndex, GamePaths, ProgramKeyBuilder, ResourceFieldMap, RoomLoader,
    WorkBlockUsage, locate_game_root, HERE)

OUTPUT_CS = os.path.join(MOD, "src", "Effects", "FfxFieldEffectDefinitions.g.cs")


class EffectKindLabel:
    """Bot: A short human label for what a program draws, from its behaviour chain."""

    KINDS = (
        ("lens flare", lambda name: "Lns" in name),
        ("rain", lambda name: name == "pppDrawRain"),
        ("mesh", lambda name: "DrawMdl" in name or "KeMdl" in name),
        ("sprite field", lambda name: name == "pppDrawShapeField"),
        ("sprites", lambda name: "DrawShape" in name or "KeShp" in name or name.startswith("pppShape")),
        ("light", lambda name: "PointLight" in name),
    )

    @classmethod
    def of(cls, behaviour_chain):
        kinds = [kind for kind, matches in cls.KINDS if any(matches(name) for name in behaviour_chain)]
        if "sprite field" in kinds and "sprites" in kinds:
            kinds.remove("sprites")
        return " + ".join(kinds) or "effect"


class FieldEffectTable:
    """Bot: Per level, the definition key of each fp entry; per definition, its kind label and reach."""

    def __init__(self, rooms, index):
        self.levels = []
        self.definitions = {}
        for room in sorted(rooms, key=lambda r: r.level):
            keys = [room.definitions[entry.program_index].key for entry in room.section.entries]
            self.levels.append((room.level, keys))
            for definition in room.definitions:
                self.definitions.setdefault(definition.key, (
                    EffectKindLabel.of(definition.program.behaviour_chain()),
                    index.key_reach(definition.key)))

    def emit_csharp(self):
        entry_count = sum(len(keys) for _, keys in self.levels)
        lines = [banner("generate_field_effect_table.py",
                        "%d levels with field effects, %d entries, %d definitions." % (
                            len(self.levels), entry_count, len(self.definitions))),
                 "using System.Collections.Frozen;",
                 "using System.Collections.Generic;",
                 "using System.Linq;",
                 "",
                 "namespace FfxUe5;",
                 "",
                 "/// <summary>Bot: The definition key of every room's fp entries, by FFX level name and entry",
                 "/// index, and each definition's kind label and reach (levels it appears in).</summary>",
                 "internal static class FfxFieldEffectDefinitions",
                 "{",
                 "    private static readonly FrozenDictionary<string, ulong[]> EntriesByLevel =",
                 "        new KeyValuePair<string, ulong[]>[]",
                 "        {"]
        for level, keys in self.levels:
            values = ", ".join("0x%sUL" % key for key in keys)
            lines.append('            new("%s", new ulong[] { %s }),' % (level, values))
        lines += ["        }.ToFrozenDictionary();",
                  "",
                  "    private static readonly FrozenDictionary<ulong, (string Kind, ushort Reach)> ByDefinition =",
                  "        new KeyValuePair<ulong, (string, ushort)>[]",
                  "        {"]
        for key in sorted(self.definitions):
            kind, reach = self.definitions[key]
            lines.append('            new(0x%sUL, ("%s", %d)),' % (key, kind, reach))
        lines += ["        }.ToFrozenDictionary();",
                  "",
                  "    public static bool TryGetEntries(string level, out ulong[] definitionByEntry)",
                  "        => EntriesByLevel.TryGetValue(level, out definitionByEntry!);",
                  "",
                  "    public static (string Kind, ushort Reach) Describe(ulong definition)",
                  '        => ByDefinition.TryGetValue(definition, out var description) ? description : ("effect", (ushort)0);',
                  "}",
                  ""]
        return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game-root", default=None)
    arguments = parser.parse_args()

    paths = GamePaths(arguments.game_root or locate_game_root(HERE))
    key_builder = ProgramKeyBuilder(ResourceFieldMap(), WorkBlockUsage())
    _, rooms = RoomLoader(paths, BehaviourCatalogue(paths.executable), key_builder).load_all()
    table = FieldEffectTable(rooms, DefinitionIndex(rooms))

    with open(OUTPUT_CS, "w", encoding="utf-8", newline="\n") as output:
        output.write(table.emit_csharp())
    print("wrote %s (%d levels, %d definitions)" % (OUTPUT_CS, len(table.levels), len(table.definitions)))


if __name__ == "__main__":
    main()
