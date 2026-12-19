using System;

namespace FfxUe5;

// Bot: Locates the register a named texture is bound to via a shader's DXBC reflection chunk.
internal static class DxbcBoundResources
{
    private const int BindingEntryBytes = 32;
    private const uint TextureInputType = 2; // D3D_SIT_TEXTURE

    public static bool TryFindTextureSlot(ReadOnlySpan<byte> bytecode, string textureName, out uint slot)
    {
        slot = 0;

        if (!DxbcReflection.TryFindChunk(bytecode, out ReadOnlySpan<byte> rdef)) return false;

        uint bindingCount  = DxbcReflection.ReadUInt32(rdef, 8);
        uint bindingOffset = DxbcReflection.ReadUInt32(rdef, 12);

        for (uint i = 0; i < bindingCount; i++)
        {
            int entry = (int)bindingOffset + (int)i * BindingEntryBytes;
            if (entry + BindingEntryBytes > rdef.Length) return false;

            if (DxbcReflection.ReadUInt32(rdef, entry + 4) != TextureInputType) continue;
            if (!DxbcReflection.ReadString(rdef, DxbcReflection.ReadUInt32(rdef, entry)).Equals(textureName, StringComparison.Ordinal)) continue;

            slot = DxbcReflection.ReadUInt32(rdef, entry + 20);
            return true;
        }

        return false;
    }
}
