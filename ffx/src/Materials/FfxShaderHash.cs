using System;

namespace FfxUe5;

// Bot: Identity of a compiled shader. Must stay in step with fnv1a64 in tools/ffx_shader_tables.py,
// which keys the generated tables.
internal static class FfxShaderHash
{
    private const ulong FnvOffsetBasis = 14695981039346656037UL;
    private const ulong FnvPrime       = 1099511628211UL;

    public static ulong Of(ReadOnlySpan<byte> bytecode)
    {
        unchecked
        {
            ulong hash = FnvOffsetBasis;
            foreach (byte b in bytecode)
            {
                hash ^= b;
                hash *= FnvPrime;
            }
            return hash;
        }
    }
}
