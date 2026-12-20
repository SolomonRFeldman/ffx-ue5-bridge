"""Generates the effect shader and blend tables from the shipped vfx* shader permutations.

Draw identity comes from hashing BOTH shaders: the pixel shader picks the shading model to run in
UE5, the vertex shader decides whether the draw can be placed in the world at all. Every vertex blob
must appear in one of the three authored sets; one in none of them stops the generator.

VARIANTS below names, for each pixel blob, which of our shading models draws the same result
(`--dump` writes the blobs out for checking a new one). The artwork register is NOT
authored - it is read from each blob's own RDEF.

Emits every consumer from one pass so they cannot drift:
    src/Effects/FfxEffectShaderTable.g.cs
    src/Effects/FfxEffectBlend.g.cs
    ue5-plugins/.../Public/Effects/FFXEffectVariant.g.h
    ue5-plugins/.../Public/Effects/FFXEffectBlend.g.h
    ue5-plugins/.../Public/Effects/FFXEffectBlendState.g.h
    ue5-plugins/FFXBridge/Shaders/FFXEffectVariant.ush

Usage:
    python generate_effect_shader_table.py [--dump <dir>]
"""

import collections
import hashlib
import os
import struct
import subprocess
import sys

from ffx_shader_tables import (
    CS_BINARY_SEARCH, MOD, SHADER_DIR, UE5_PUBLIC, UE5_SHADERS, banner, fnv1a64, iter_chunks,
    iter_dxbc_blobs, locate_fxc, main_name_of, program_type, read_string, screaming_snake,
    write_hash_array, write_value_array)

OUTPUT_CS = os.path.join(MOD, "src", "Effects", "FfxEffectShaderTable.g.cs")
OUTPUT_BLEND_CS = os.path.join(MOD, "src", "Effects", "FfxEffectBlend.g.cs")
OUTPUT_H = os.path.join(UE5_PUBLIC, "Effects", "FFXEffectVariant.g.h")
OUTPUT_BLEND_H = os.path.join(UE5_PUBLIC, "Effects", "FFXEffectBlend.g.h")
OUTPUT_BLEND_STATE_H = os.path.join(UE5_PUBLIC, "Effects", "FFXEffectBlendState.g.h")
OUTPUT_USH = os.path.join(UE5_SHADERS, "FFXEffectVariant.ush")

# Bot: phyrebrokenscreen joins the vfx mains because its battle-transition shards are ordinary
# screen-space effect draws - NDC geometry, per-vertex tint - just not authored under a vfx name.
SOURCE_PREFIXES = ("vfx", "phyrebrokenscreen")

# Bot: Shading models. SHADED_VARIANTS below names the ones FFXEffect.ush shades; the rest are
# recognised on the wire and dropped rather than approximated. Values are wire format; never renumber.
VARIANT_IDS = {
    "Modulate":                 1,
    "ModulateOpaqueTexture":    2,
    "ModulateFlipV":            3,
    "Premultiplied":            4,
    "PremultipliedCameraFade":  5,
    "PremultipliedDoubled":     6,
    "PremultipliedTintAlpha":   7,
    "PremultipliedCutout30":    8,
    "PremultipliedCutout10":    9,
    "PremultipliedCutout03":    10,
    "StraightAlpha":            11,
    "StraightAlphaCameraFade":  12,
    "Grayscale":                13,
    "ExtendedAlphaLower":       14,
    "ExtendedAlphaUpper":       15,
    "TintOnly":                 16,
    "TintPremultiplied":        17,
    "TintPremultipliedClamped": 18,
    "TintStraight":             19,
    "TintExtendedAlphaLower":   20,
    "TintExtendedAlphaUpper":   21,
    "Clut":                     22,
    "ClutReversed":             23,
    "Yiq":                      24,
    "DttSpecialLower":          25,
    "DttSpecialUpper":          26,
    "SubtractTarget":           27,
    "GroundSpecial":            28,
    "WaterWithNormal":          29,
    "WaterWithNormalAdditive":  30,
    "Video":                    31,
    "Logo":                     32,
    "PremultipliedSlotZero":    33,
    "ModulateOpaqueTextureFlipV": 34,
}

# Bot: Must match the cases in FFXEffect.usf's ShadeVariant switch.
SHADED_VARIANTS = frozenset(VARIANT_IDS[name] for name in (
    "Modulate", "ModulateOpaqueTexture", "ModulateFlipV", "ModulateOpaqueTextureFlipV",
    "Premultiplied", "PremultipliedCameraFade", "PremultipliedDoubled", "PremultipliedTintAlpha",
    "PremultipliedCutout30", "PremultipliedCutout10", "PremultipliedCutout03",
    "PremultipliedSlotZero",
    "StraightAlpha", "StraightAlphaCameraFade", "Grayscale",
    "ExtendedAlphaLower", "ExtendedAlphaUpper",
    "DttSpecialLower", "DttSpecialUpper",
    "TintOnly", "TintPremultiplied", "TintPremultipliedClamped", "TintStraight",
    "TintExtendedAlphaLower", "TintExtendedAlphaUpper",
))

# Bot: The blend equations a capture has actually shown, named after what they do rather than after
# the shader that used them - one main issues draws under several. Never renumber.
BLEND_EQUATIONS = [
    ("Additive",        1, "ONE",       "ONE",           "ADD"),
    ("AlphaAdditive",   2, "SRC_ALPHA", "ONE",           "ADD"),
    ("Premultiplied",   3, "ONE",       "INV_SRC_ALPHA", "ADD"),
    ("AlphaBlend",      4, "SRC_ALPHA", "INV_SRC_ALPHA", "ADD"),
    ("Modulate",        5, "ZERO",      "INV_SRC_ALPHA", "ADD"),
    ("Subtract",        6, "ONE",       "SRC_ALPHA",     "SUBTRACT"),
    ("ReverseSubtract", 7, "ONE",       "ONE",           "REV_SUBTRACT"),
]

RHI_FACTOR = {
    "ONE":           "BF_One",
    "ZERO":          "BF_Zero",
    "SRC_ALPHA":     "BF_SourceAlpha",
    "INV_SRC_ALPHA": "BF_InverseSourceAlpha",
}

RHI_OPERATION = {
    "ADD":          "BO_Add",
    "SUBTRACT":     "BO_Subtract",
    "REV_SUBTRACT": "BO_ReverseSubtract",
}

# Bot: Pixel blob (md5 prefix) -> the shading model UE5 draws it with.
VARIANTS = {
    "053467a6": "TintOnly",
    "0f0df0ca": "Premultiplied",
    "1206adec": "StraightAlpha",
    "1354851b": "StraightAlphaCameraFade",
    "180b24f8": "PremultipliedCutout30",
    "1899fdcc": "TintOnly",
    "1d453f27": "TintStraight",
    "1e9c12d4": "DttSpecialLower",
    "1f432444": "TintPremultiplied",
    "248cc23e": "Logo",
    "29eeabf8": "PremultipliedTintAlpha",
    "2d453327": "ExtendedAlphaUpper",
    "3349534f": "WaterWithNormal",
    "467a7914": "ClutReversed",
    "46c37a5a": "PremultipliedSlotZero",
    "5080635a": "PremultipliedCutout03",
    "5144962c": "ExtendedAlphaLower",
    "5bf61a76": "StraightAlpha",
    "5ca4c08b": "PremultipliedDoubled",
    "600297ef": "TintPremultiplied",
    "738f4635": "ModulateOpaqueTexture",
    "90493dcb": "Premultiplied",
    "936682fc": "GroundSpecial",
    "9857a082": "Premultiplied",
    "9b1eb76a": "ModulateOpaqueTextureFlipV",
    "98dacea7": "Video",
    "a3026b2d": "Modulate",
    "acf7bc4e": "TintExtendedAlphaLower",
    "adc93c8a": "WaterWithNormalAdditive",
    "aff031b9": "Clut",
    "b26ee7f4": "TintStraight",
    "b5b1b015": "Clut",
    "c125d94d": "TintExtendedAlphaLower",
    "c1982be2": "Grayscale",
    "c4f3569c": "PremultipliedCutout10",
    "c79f7eb1": "DttSpecialUpper",
    "d3b91cca": "Premultiplied",
    "d50f9020": "ModulateFlipV",
    "d69d8c1e": "TintExtendedAlphaUpper",
    "dd2673af": "StraightAlpha",
    "e4b890f6": "SubtractTarget",
    "e5319734": "TintPremultipliedClamped",
    "ecf87b18": "PremultipliedCameraFade",
    "f099ffa8": "Premultiplied",
    "f7d6616e": "Yiq",
    "f97035fc": "TintExtendedAlphaUpper",
}

# Bot: vfxzclearshader/vfxperszclearshader's blob, which passes the vertex colour on, shared with chreasyshadow. Both vfx
# mains are excluded through their vertex shaders, so it has no world-space user left to serve.
# Bot: phyrebrokenscreen's fullscreen quads. They shade from a constant buffer rather than from a
# vertex colour, which the effect pass has no way to express, so the screen cover and frozen blit are
# driven from the filter state channel instead.
EXCLUDED_PIXEL_SHADERS = {"738bf816", "e161c00c", "71db1c32", "77c9c392"}

# Bot: These pass POSITION on with a w of 1 - it is already NDC, so nothing needs
# unprojecting and the effect pass hands these an identity transform.
SCREEN_SPACE_VERTEX_SHADERS = {
    "f4796bd5",  # Bot: vfxscreenfiltershader          tint is COLOR0 undoubled
    "d2a6b8e4",  # Bot: vfxnoiseblurshader(+additive)  tint is COLOR0 * 2
    "97deffc4",  # Bot: vfxfflogo                      UV arrives u-flipped
    "c1bf6440",  # Bot: phyrebrokenscreen              battle-transition shards, tint is COLOR0 undoubled
}

# Bot: Depth clears. Their pixel blob is in EXCLUDED_PIXEL_SHADERS too, so the pixel gate would drop
# them anyway - listed so the intent is stated rather than relied upon.
REJECTED_VERTEX_SHADERS = {
    "54b8d738",  # Bot: vfxzclearshader                far-plane depth clear
    "16deddc1",  # Bot: vfxperszclearshader            transforms, but writes z into w
    "17aff6cf",  # Bot: phyrebrokenscreen              fullscreen cover quad, no per-vertex colour
}


# Bot: Reviewed and transported: each derives SV_POSITION.w from a matrix transform, so the
# perspective divide can be undone and the draw placed in the world.
WORLD_SPACE_VERTEX_SHADERS = {
    "0f0c41ef",  # Bot: vfxadditivenclipshader, vfxadditiveshader, vfxadditivezwriteshader, vfxsubstractzwriteshader, vfxsubstractzwriteshader2
    "11fa3523",  # Bot: vfxshapeshader, vfxshapezwriteshader, vfxsubstract2zmatshader, vfxsubstractzmatshader, vfxzmatadditiveshader, vfxzmatadditivezwriteshader
    "2087d16f",  # Bot: vfxdttspecialshader
    "20e6bc3f",  # Bot: vfxnzadditiveshadernt
    "21cc230c",  # Bot: vfxshapeshadernt
    "2d8a7382",  # Bot: vfxaddtiveclutzmat
    "3a31ed24",  # Bot: vfxetnblendingzwritelightshader
    "3a9061f0",  # Bot: vfxmodulatelightshader
    "3fa87a5d",  # Bot: vfxadditiveclutshader, vfxtkruntimeclutshader
    "5000924d",  # Bot: vfxetnbledingshader, vfxgrayscaleshader, vfxnzadditiveshader, vfxseawaveshader, vfxzwritealphatestshader
    "51815611",  # Bot: vfxntnbledingzwriteshader
    "59e8140a",  # Bot: vfxadditivewaterwithnormalshader
    "5bcca847",  # Bot: vfxmodulateyiqshader
    "603c57cb",  # Bot: vfxseawaveshadernt
    "833ad43a",  # Bot: vfxdefaultshader, vfxextendedalphamodulatentshader, vfxextendedalphamodulateshader, vfxsubstractnotexture, vfxsubstractshader, vfxsubstractshader2, vfxzwritenclipshader, vfxzwriteshader
    "849bb026",  # Bot: vfxetnbledingzwriteshader
    "88df3d71",  # Bot: vfxetnbledingzwritenclipshader, vfxnoztestshader, vfxnoztestzwriteshader
    "89b0a679",  # Bot: vfxadditiveshadernt, vfxadditivezwriteshadernt
    "8ac799cd",  # Bot: vfxzmatadditiventshader
    "a0d53607",  # Bot: vfxetnbledingzwritezmatshader, vfxzmatadditivenoztestshader
    "a32dd8b6",  # Bot: vfxgroundspecialshader
    "bf4019a7",  # Bot: vfxscreenshiftnoztestzwriteshader
    "c239776c",  # Bot: vfxsubstractshader3
    "cbb13d95",  # Bot: vfxtexturevideo, vfxwaterspecialshader
    "d00cc801",  # Bot: vfxsubstractclutshader
    "d15c6795",  # Bot: vfxextendedalphamodulatentzmatshader
    "d949cbb5",  # Bot: vfxwaterwithnormalshader
    "dba5a453",  # Bot: vfxnotextureshader, vfxnotexturezwriteshader, vfxsubstractshader2nt, vfxsubstractshadernt, vfxsubstractzwriteshadernt
    "edb7b754",  # Bot: vfxzmatadditivenoztestntshader
    "f5bb1364",  # Bot: vfxdefaultshadermagic662
}


# Bot: What a blob calls the texture it shades with. The vfx mains authored one name; the ones that
# shade from a copy of the screen authored another.
ARTWORK_TEXTURE_NAMES = ("TextureSampler", "ColorBuffer")


def artwork_register(blob: bytes) -> int:
    """The t register the artwork texture binds, from the blob's RDEF; -1 when it samples none."""
    for fourcc, offset in iter_chunks(blob):
        if fourcc != b"RDEF":
            continue
        rdef = offset + 8
        binding_count = struct.unpack_from("<I", blob, rdef + 8)[0]
        binding_offset = struct.unpack_from("<I", blob, rdef + 12)[0]
        for i in range(binding_count):
            entry = rdef + binding_offset + i * 32
            name = read_string(blob, rdef + struct.unpack_from("<I", blob, entry)[0])
            input_type = struct.unpack_from("<I", blob, entry + 4)[0]
            bind_point = struct.unpack_from("<I", blob, entry + 20)[0]
            if input_type == 2 and name in ARTWORK_TEXTURE_NAMES:  # Bot: D3D_SIT_TEXTURE
                return bind_point
        return -1
    return -1


def main() -> int:
    dump_dir = None
    if "--dump" in sys.argv:
        dump_dir = sys.argv[sys.argv.index("--dump") + 1]
        os.makedirs(dump_dir, exist_ok=True)

    # Bot: Authored, not derived, so it emits before the shader directory is needed.
    write_blend_cs()
    write_blend_h()

    if not os.path.isdir(SHADER_DIR):
        print(f"shader directory not found: {SHADER_DIR}", file=sys.stderr)
        return 1

    files = sorted(
        f for f in os.listdir(SHADER_DIR)
        if f.endswith(".phyre") and f.split("#")[0].lower().startswith(SOURCE_PREFIXES))

    blobs = {}
    mains_by_md5 = collections.defaultdict(set)
    types = {}

    for name in files:
        with open(os.path.join(SHADER_DIR, name), "rb") as handle:
            data = handle.read()
        for blob in iter_dxbc_blobs(data):
            md5 = hashlib.md5(blob).hexdigest()[:8]
            blobs[md5] = blob
            mains_by_md5[md5].add(main_name_of(name))
            types[md5] = program_type(blob)

    pixel = {m: b for m, b in blobs.items() if types[m] == "ps"}
    vertex = {m: b for m, b in blobs.items() if types[m] == "vs"}

    # Bot: A vertex blob that appears without being in either set is a permutation nobody has read yet.
    # Dump it, look at what it writes to o0, and add it to one list or the other.
    listed_vertex = (
        SCREEN_SPACE_VERTEX_SHADERS | REJECTED_VERTEX_SHADERS | WORLD_SPACE_VERTEX_SHADERS)
    unreviewed = set(vertex) - listed_vertex
    retired = listed_vertex - set(vertex)
    if unreviewed or retired:
        for md5 in sorted(unreviewed):
            print(f"unreviewed vertex blob {md5} in {sorted(mains_by_md5[md5])}", file=sys.stderr)
        for md5 in sorted(retired):
            print(f"listed vertex blob {md5} no longer exists on disk", file=sys.stderr)
        print("check them with --dump and update the vertex shader lists", file=sys.stderr)
        return 1

    unknown = set(pixel) - set(VARIANTS) - EXCLUDED_PIXEL_SHADERS
    stale = (set(VARIANTS) | EXCLUDED_PIXEL_SHADERS) - set(pixel)
    if unknown or stale:
        for md5 in sorted(unknown):
            print(f"unclassified pixel blob {md5} in {sorted(mains_by_md5[md5])}", file=sys.stderr)
        for md5 in sorted(stale):
            print(f"authored blob {md5} no longer exists on disk", file=sys.stderr)
        print("check them with --dump and update VARIANTS", file=sys.stderr)
        return 1

    if dump_dir:
        fxc = locate_fxc()
        for md5, blob in sorted(blobs.items()):
            stem = os.path.join(dump_dir, f"{types[md5]}_{md5}")
            with open(stem + ".cso", "wb") as out:
                out.write(blob)
            if fxc:
                listing = subprocess.run(
                    [fxc, "/nologo", "/dumpbin", stem + ".cso"], capture_output=True, text=True)
                with open(stem + ".txt", "w") as out:
                    out.write(listing.stdout or listing.stderr)
        print(f"dumped {len(blobs)} blobs to {dump_dir}")

    # Bot: Pixel rows: (fnv, variant id, artwork register), sorted by hash for binary search.
    pixel_rows = sorted(
        (fnv1a64(blob), VARIANT_IDS[VARIANTS[md5]], artwork_register(blob), md5)
        for md5, blob in pixel.items() if md5 not in EXCLUDED_PIXEL_SHADERS)

    world_rows = sorted(
        (fnv1a64(blob), md5) for md5, blob in vertex.items()
        if md5 in WORLD_SPACE_VERTEX_SHADERS)

    screen_rows = sorted(
        (fnv1a64(blob), md5) for md5, blob in vertex.items()
        if md5 in SCREEN_SPACE_VERTEX_SHADERS)

    write_table_cs(pixel_rows, world_rows, screen_rows, len(files))
    write_variant_h(len(files))

    shaded = sum(1 for _, v, _, _ in pixel_rows if v in SHADED_VARIANTS)
    print(f"{len(files)} vfx files -> {len(pixel)} pixel blobs "
          f"({len(pixel_rows)} in table, {shaded} shaded), "
          f"{len(vertex)} vertex blobs "
          f"({len(world_rows)} world-space, {len(screen_rows)} screen-space)")
    for path in (OUTPUT_CS, OUTPUT_BLEND_CS, OUTPUT_H, OUTPUT_BLEND_H, OUTPUT_BLEND_STATE_H,
                 OUTPUT_USH):
        print(f"wrote {path}")
    return 0


def write_table_cs(pixel_rows, world_rows, screen_rows, file_count):
    names_by_id = {v: k for k, v in VARIANT_IDS.items()}

    with open(OUTPUT_CS, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner(
            "generate_effect_shader_table.py",
            f"{file_count} vfx*.fx.phyre files -> {len(pixel_rows)} pixel blobs, "
            f"{len(world_rows)} world-space",
            f"and {len(screen_rows)} screen-space vertex blobs."))

        out.write("""
namespace FfxUe5;

/// <summary>Bot: The shading model an effect pixel-shader blob implements. Values are wire format,
/// mirrored by EFFXEffectVariant in UE5; both are emitted together so they cannot drift.</summary>
internal enum FfxEffectVariant : byte
{
    None = 0,
""")
        for value in sorted(names_by_id):
            out.write(f"    {names_by_id[value]} = {value},\n")

        out.write("""}

/// <summary>Bot: Resolves an effect draw's shading model and artwork register from its pixel-shader
/// bytecode hash, and how its vertex shader emits position: world-space, which unprojects back
/// into the scene, or screen-space, which is already NDC and is drawn as an overlay. A draw is an
/// effect only when the pixel model resolves and the vertex shader is in one of the two sets.</summary>
internal static class FfxEffectShaderTable
{
    public static bool TryResolvePixel(
        ulong bytecodeHash, out FfxEffectVariant variant, out int artworkRegister)
    {
        int index = IndexOf(PixelHashes, bytecodeHash);
        if (index < 0)
        {
            variant = FfxEffectVariant.None;
            artworkRegister = -1;
            return false;
        }

        variant = (FfxEffectVariant)Variants[index];
        artworkRegister = ArtworkRegisters[index];
        return true;
    }

    public static bool IsWorldSpaceVertexShader(ulong bytecodeHash)
        => IndexOf(WorldSpaceVertexHashes, bytecodeHash) >= 0;

    public static bool IsScreenSpaceVertexShader(ulong bytecodeHash)
        => IndexOf(ScreenSpaceVertexHashes, bytecodeHash) >= 0;

""")
        out.write(CS_BINARY_SEARCH)
        out.write("\n")

        write_hash_array(out, "PixelHashes", pixel_rows)
        out.write("\n")
        write_value_array(out, "byte[] Variants", pixel_rows, lambda row: row[1])
        out.write("\n")
        write_value_array(out, "sbyte[] ArtworkRegisters", pixel_rows, lambda row: row[2])
        out.write("\n")
        write_hash_array(out, "WorldSpaceVertexHashes", world_rows)
        out.write("\n")
        write_hash_array(out, "ScreenSpaceVertexHashes", screen_rows)
        out.write("}\n")


BLEND_BANNER = (
    "The blend equations FFX composites effects with. The mod classifies a bound",
    "D3D11_BLEND_DESC into them and UE5 turns them back into RHI state.",
)


def write_blend_cs():
    with open(OUTPUT_BLEND_CS, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner("generate_effect_shader_table.py", *BLEND_BANNER))
        out.write("""
using Windows.Win32.Graphics.Direct3D11;

namespace FfxUe5;

internal enum FfxEffectBlend
{
    None = 0,
""")
        width = max(len(name) for name, _, _, _, _ in BLEND_EQUATIONS)
        for name, value, source, destination, operation in BLEND_EQUATIONS:
            out.write(f"    {name:<{width}} = {value},   // {source}, {destination}, {operation}\n")

        out.write("""}

/// <summary>Bot: Only the equations a capture has actually shown are named; anything else stays None
/// and keeps the draw on the ordinary scene path rather than guessing at a blend state.</summary>
internal static class FfxEffectBlendTable
{
    public static FfxEffectBlend Classify(
        D3D11_BLEND source, D3D11_BLEND destination, D3D11_BLEND_OP operation) =>
        (source, destination, operation) switch
        {
""")
        for name, _, source, destination, operation in BLEND_EQUATIONS:
            out.write(f"            (D3D11_BLEND.D3D11_BLEND_{source}, "
                      f"D3D11_BLEND.D3D11_BLEND_{destination}, "
                      f"D3D11_BLEND_OP.D3D11_BLEND_OP_{operation})\n"
                      f"                => FfxEffectBlend.{name},\n\n")

        out.write("            _ => FfxEffectBlend.None,\n        };\n}\n")


def write_blend_h():
    count = max(value for _, value, _, _, _ in BLEND_EQUATIONS) + 1

    with open(OUTPUT_BLEND_H, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner("generate_effect_shader_table.py", *BLEND_BANNER))
        out.write("""
#pragma once

#include "CoreMinimal.h"

enum class EFFXEffectBlend : uint8
{
    None = 0,
""")
        width = max(len(name) for name, _, _, _, _ in BLEND_EQUATIONS)
        for name, value, source, destination, operation in BLEND_EQUATIONS:
            out.write(f"    {name:<{width}} = {value},   // {source}, {destination}, {operation}\n")

        out.write(f"}};\n\ninline constexpr uint8 FFXEffectBlendCount = {count};\n")

    with open(OUTPUT_BLEND_STATE_H, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner(
            "generate_effect_shader_table.py",
            "The RHI state for each blend equation. Its own header so the enum can be included",
            "without dragging RHIStaticStates.h through everything that parses a draw."))
        out.write("""
#pragma once

#include "Effects/FFXEffectBlend.g.h"
#include "RHIStaticStates.h"

// Bot: Raw RHI state, not a material blend mode - UE5 materials have no subtractive option.
inline FRHIBlendState* FFXEffectBlendState(EFFXEffectBlend Blend)
{
    switch (Blend)
    {
""")
        for name, _, source, destination, operation in BLEND_EQUATIONS:
            out.write(f"    case EFFXEffectBlend::{name}:   // {source}, {destination}, {operation}\n"
                      f"        return TStaticBlendState<CW_RGB, {RHI_OPERATION[operation]}, "
                      f"{RHI_FACTOR[source]}, {RHI_FACTOR[destination]}>::GetRHI();\n\n")

        out.write("    default:\n        return TStaticBlendState<>::GetRHI();\n    }\n}\n")


def write_variant_h(file_count):
    names_by_id = {v: k for k, v in VARIANT_IDS.items()}

    variant_banner = (
        "Mirrors FfxEffectVariant in the mod; all consumers are emitted together so they cannot drift.",
        "FFXEffect.ush has our shading for the ones UE5 draws; FFXEffect.usf drops the rest.",
    )

    with open(OUTPUT_H, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner("generate_effect_shader_table.py", *variant_banner))
        out.write("""
#pragma once

#include "CoreMinimal.h"

enum class EFFXEffectVariant : uint8
{
    None = 0,
""")
        for value in sorted(names_by_id):
            out.write(f"    {names_by_id[value]} = {value},\n")

        out.write(f"}};\n\ninline constexpr uint8 FFXEffectVariantMax = {max(names_by_id)};\n")

    # Bot: The shader switches on the same values; emitted rather than hand-mirrored in FFXEffect.usf.
    with open(OUTPUT_USH, "w", encoding="utf-8", newline="\n") as out:
        out.write(banner("generate_effect_shader_table.py", *variant_banner))
        out.write("\n#pragma once\n\n")
        width = max(len(screaming_snake(n)) for n in names_by_id.values())
        for value in sorted(names_by_id):
            define = f"EFFECT_VARIANT_{screaming_snake(names_by_id[value])}"
            out.write(f"#define {define:<{width + 15}} {value}\n")


if __name__ == "__main__":
    raise SystemExit(main())
