using System;
using System.Collections.Generic;

using Fahrenheit.Events;

namespace FfxUe5;

// Identifies which main FFX effect a draw belongs to by hashing its pixel shader bytecode.
internal sealed class MainShaderResolver
{
    private readonly Dictionary<nint, FfxMainShader> _mainByPixelShader = new();

    public void OnPixelShaderCreated(PixelShaderCreatedEventArgs e)
    {
        if (e.PixelShader == 0 || e.Bytecode.IsEmpty) return;

        _mainByPixelShader[e.PixelShader] = FfxMainShaderTable.Resolve(FnvHashBytes(e.Bytecode));
    }

    public FfxMainShader Resolve(nint pixelShader) =>
        _mainByPixelShader.TryGetValue(pixelShader, out FfxMainShader main) ? main : FfxMainShader.Unknown;

    // Must stay in step with fnv1a64 in tools/generate_main_shader_table.py, which keys the table.
    private static ulong FnvHashBytes(ReadOnlySpan<byte> data)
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
