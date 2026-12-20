"""Generates the main-shader lookup tables from the game's shipped shader permutations.

FFX's compiled shaders in PS3Data/Shaders/d3d11/ are permutations of ~79 main .fx files, named
"<main>.fx#<md5>.phyre". The game hands those exact bytes to CreateVertex/PixelShader, so hashing
a bound shader identifies the main effect a draw belongs to.

Emits the lookup as source rather than reading these files at runtime, because the extracted
directory is not present on a clean install. Blobs appearing under more than one main are dropped
- shared depth/shadow passes carry no single identity.

Usage (paths default to this repo's layout):
    python generate_main_shader_table.py [shader_dir] [output_cs] [output_h]
"""

import collections
import os
import re
import sys

from ffx_shader_tables import (
    CS_BINARY_SEARCH, MOD, SHADER_DIR, UE5_PUBLIC, banner, fnv1a64, iter_dxbc_blobs, main_name_of,
    write_hash_array, write_value_array)

DEFAULT_SHADERS = SHADER_DIR
DEFAULT_OUTPUT = os.path.join(MOD, "src", "Materials", "FfxMainShaderTable.g.cs")

# Bot: The UE5 side needs the same main list to name what it received. Generated from the same pass so
# the two enums cannot drift; only the names cross the boundary, the hash table stays mod-side.
DEFAULT_UE5_HEADER = os.path.join(UE5_PUBLIC, "FFXMaterials", "FFXMainShader.g.h")

# Bot: The mains that matter for material selection; everything else keeps a generated name.
FRIENDLY_NAMES = {
    "phyrechrlitshader": "ChrLit",
    "phyredefaultlitshader": "DefaultLit",
    "phyrewatershader": "Water",
    "phyreiceshader": "Ice",
    "phyreuvanimationshader": "UvAnimation",
    "phyreprerenderedshader": "Prerendered",
    "phyrewaveshader": "Wave",
    "additiveeffectsshader": "AdditiveEffects",
}


# Bot: Switch names sit in plaintext between the effect path and the first DXBC blob. The required
# underscore also keeps the path's uppercase-hex md5 from matching.
SWITCH_PATTERN = re.compile(rb"[A-Z][A-Z0-9]*(?:_[A-Z0-9]+)+")


def switches_for(data: bytes) -> frozenset:
    anchor = data.find(b".fx#")
    end = data.find(b"DXBC")
    if anchor < 0 or end <= anchor:
        return frozenset()
    return frozenset(s.decode() for s in SWITCH_PATTERN.findall(data[anchor:end]))


def switch_identifier(name: str) -> str:
    return "".join(part.capitalize() for part in name.split("_"))


def identifier_for(main: str, taken: set) -> str:
    if main in FRIENDLY_NAMES:
        return FRIENDLY_NAMES[main]

    stem = main
    if stem.startswith("phyre"):
        stem = stem[len("phyre"):]
    if stem.endswith("shader"):
        stem = stem[:-len("shader")]

    name = "".join(part.capitalize() for part in re.split(r"[^a-z0-9]+", stem or main) if part)
    if not name or name[0].isdigit():
        name = "Shader" + name

    candidate, n = name, 2
    while candidate in taken:
        candidate, n = f"{name}{n}", n + 1
    return candidate


def main() -> int:
    shader_dir = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_SHADERS
    output = sys.argv[2] if len(sys.argv) > 2 else DEFAULT_OUTPUT
    ue5_header = sys.argv[3] if len(sys.argv) > 3 else DEFAULT_UE5_HEADER

    if not os.path.isdir(shader_dir):
        print(f"shader directory not found: {shader_dir}", file=sys.stderr)
        print("point this at the extracted PS3Data/Shaders/d3d11 directory", file=sys.stderr)
        return 1

    mains_by_hash = collections.defaultdict(set)
    switch_sets_by_hash = collections.defaultdict(list)
    all_switches = set()
    files = sorted(f for f in os.listdir(shader_dir) if f.endswith(".phyre"))

    for name in files:
        main = main_name_of(name)
        with open(os.path.join(shader_dir, name), "rb") as handle:
            data = handle.read()
        file_switches = switches_for(data)
        all_switches |= file_switches
        for blob in iter_dxbc_blobs(data):
            h = fnv1a64(blob)
            mains_by_hash[h].add(main)
            switch_sets_by_hash[h].append(file_switches)

    unambiguous = {h: next(iter(m)) for h, m in mains_by_hash.items() if len(m) == 1}
    dropped = len(mains_by_hash) - len(unambiguous)

    if len(all_switches) > 64:
        print(f"switch union exceeds 64 bits ({len(all_switches)}); widen the mask", file=sys.stderr)
        return 1

    switch_names = sorted(all_switches)
    bit_for = {name: index for index, name in enumerate(switch_names)}

    # Bot: A blob shared by several permutations keeps only the switches every containing file agrees on.
    def switch_mask(h: int) -> int:
        mask = 0
        for name in frozenset.intersection(*switch_sets_by_hash[h]):
            mask |= 1 << bit_for[name]
        return mask

    # Bot: Lowest enum values go to the most-used mains, so the common cases stay readable in logs.
    order = [m for m, _ in collections.Counter(unambiguous.values()).most_common()]
    taken, names = set(), {}
    for main in order:
        names[main] = identifier_for(main, taken)
        taken.add(names[main])

    ids = {main: index + 1 for index, main in enumerate(order)}
    rows = sorted(unambiguous.items())

    with open(output, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner(
            "generate_main_shader_table.py",
            f"{len(files)} .fx.phyre files -> {len(rows)} unambiguous blobs, "
            f"{dropped} shared ones dropped."))
        out.write(f"""
namespace FfxUe5;

/// <summary>Bot: The main effect a compiled shader was built from.</summary>
internal enum FfxMainShader : byte
{{
    Unknown = 0,
""")
        for main in order:
            out.write(f"    {names[main]} = {ids[main]}, // {main}\n")

        out.write("""}

/// <summary>Bot: The compile-time switches the shader's permutation file declares.</summary>
[System.Flags]
internal enum FfxShaderSwitches : ulong
{
    None = 0,
""")
        for name in switch_names:
            out.write(f"    {switch_identifier(name)} = 1ul << {bit_for[name]}, // {name}\n")

        out.write(f"""}}

/// <summary>Bot: Maps a shader's bytecode hash to the main effect and switch set it was compiled
/// from. Switches keep only what every file containing the blob agrees on.</summary>
internal static class FfxMainShaderTable
{{
    public static FfxMainShader Resolve(ulong bytecodeHash)
    {{
        int index = IndexOf(Hashes, bytecodeHash);
        return index >= 0 ? (FfxMainShader)Mains[index] : FfxMainShader.Unknown;
    }}

    public static FfxShaderSwitches ResolveSwitches(ulong bytecodeHash)
    {{
        int index = IndexOf(Hashes, bytecodeHash);
        return index >= 0 ? (FfxShaderSwitches)Switches[index] : FfxShaderSwitches.None;
    }}

""")
        out.write(CS_BINARY_SEARCH)
        out.write("\n")

        write_hash_array(out, "Hashes", rows)
        out.write("\n")
        write_value_array(out, "byte[] Mains", rows, lambda row: ids[row[1]])
        out.write("\n")
        write_hash_array(out, "Switches", rows, hash_of=lambda row: switch_mask(row[0]))
        out.write("}\n")

    with open(ue5_header, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner(
            "generate_main_shader_table.py",
            "Mirrors FfxMainShader in the mod; both are emitted together so they cannot drift."))
        out.write("""
#pragma once

#include "CoreMinimal.h"

enum class EFFXMainShader : uint8
{
    Unknown = 0,
""")
        for main in order:
            out.write(f"    {names[main]} = {ids[main]},\n")

        out.write("""};

inline const TCHAR* FFXMainShaderName(EFFXMainShader Main)
{
    switch (Main)
    {
""")
        for main in order:
            out.write(f"        case EFFXMainShader::{names[main]}: return TEXT(\"{names[main]}\");\n")

        out.write("""        default: return TEXT("Unknown");
    }
}
""")

    print(f"{len(files)} files -> {len(mains_by_hash)} distinct blobs, "
          f"{len(rows)} unambiguous, {dropped} dropped")
    print(f"{len(order)} main effects, {len(switch_names)} distinct switches")
    for main, count in collections.Counter(unambiguous.values()).most_common(8):
        print(f"  {count:5d}  {names[main]:<20} {main}")
    print(f"wrote {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
