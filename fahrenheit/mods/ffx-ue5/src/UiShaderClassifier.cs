using System;
using System.Collections.Generic;

using Fahrenheit.Events;

namespace FfxUe5;

internal enum UiShaderKind : byte
{
    Unknown            = 0,
    FontGlyph          = 1,
    SolidPremultiplied = 2,
    SolidScaleBias     = 3,
    GenericShape       = 4,
    WaterBackground    = 5,
}

// Identifies which pixel shaders render FFX's 2D UI, by hashing each shader's DXBC bytecode
// against a table of confirmed hashes.
internal sealed class UiShaderClassifier
{
    // To add a new entry (e.g. a UI element that isn't mirroring correctly today):
    //   1. In OnPixelShaderCreated, temporarily dump e.Bytecode to a file keyed by
    //      e.PixelShader (or by a running counter) for every shader created — e.g.
    //      File.WriteAllBytes($"ps_{n}.dxbc", e.Bytecode.ToArray()).
    //   2. Get the element you care about on screen, note which dump(s) appeared around then,
    //      and disassemble those .dxbc files with any DXBC disassembler (e.g. the D3D SDK's
    //      `d3dcompiler`/`fxc` line of tools, or a standalone DXBC disassembler).
    //   3. Read the actual instructions to confirm what it does (which texture slot it samples,
    //      whether it uses vertex color, any color-curve math) — don't assume from timing alone,
    //      a shader bound "around the same time" isn't necessarily the one that rendered it.
    //   4. Once confirmed, hash the raw .dxbc bytes with the same FNV-1a params as FnvHashBytes
    //      and add [hash] = UiShaderKind.... below. If it needs different mirror-eligibility
    //      behavior than the existing kinds, add a new UiShaderKind and extend IsMirrorable.
    private static readonly Dictionary<ulong, UiShaderKind> KnownShaderHashes = new()
    {
        [0x2D22729D3724045AUL] = UiShaderKind.FontGlyph,          // font/glyph
        [0x89E9824CA0AAD4A2UL] = UiShaderKind.WaterBackground,    // title-screen water background
        [0x0B169CEA3EFCF1CBUL] = UiShaderKind.SolidPremultiplied, // solid-color rect (premultiplied alpha)
        [0xA3A6EE6AF3D75147UL] = UiShaderKind.SolidScaleBias,     // solid-color rect (scale/bias)
        [0x08B62FE4F7B49BC5UL] = UiShaderKind.GenericShape,       // generic textured shape (modulate x2)
    };

    private readonly Dictionary<nint, UiShaderKind> _pixelShaderKinds = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        ulong hash = FnvHashBytes(e.Bytecode);

        if (KnownShaderHashes.TryGetValue(hash, out UiShaderKind kind))
            _pixelShaderKinds[e.PixelShader] = kind;
        else
            _pixelShaderKinds.Remove(e.PixelShader);
    }

    public bool ShouldMirror(nint pixelShader) => IsMirrorable(KindOf(pixelShader));

    private UiShaderKind KindOf(nint pixelShader) =>
        _pixelShaderKinds.TryGetValue(pixelShader, out UiShaderKind kind) ? kind : UiShaderKind.Unknown;

    private static bool IsMirrorable(UiShaderKind kind) =>
        kind is UiShaderKind.FontGlyph or UiShaderKind.GenericShape
             or UiShaderKind.SolidPremultiplied or UiShaderKind.SolidScaleBias;

    internal static ulong FnvHashBytes(ReadOnlySpan<byte> data)
    {
        const ulong FnvOffsetBasis = 14695981039346656037UL;
        const ulong FnvPrime       = 1099511628211UL;

        unchecked
        {
            ulong hash = FnvOffsetBasis;
            foreach (byte b in data)
            {
                hash ^= b;
                hash *= FnvPrime;
            }
            return hash;
        }
    }
}
