using System;
using System.Buffers.Binary;

namespace FfxUe5;

// Bot: Locates a named constant-buffer variable via a shader's DXBC reflection chunk. Offsets differ
// per shader variant, so they are read per shader rather than assumed.
internal static class DxbcConstantBuffer
{
    private const int ConstantBufferEntryBytes = 28;
    private const int VariableEntryBytesSm4 = 24;
    private const int VariableEntryBytesSm5 = 40;

    private const uint VariableUsedFlag = 2; // D3D_SVF_USED

    public static bool TryFindVariableOffset(
        ReadOnlySpan<byte> bytecode, string bufferName, string variableName, out uint byteOffset) =>
        TryFindVariable(bytecode, bufferName, variableName, out byteOffset, out _);

    // Bot: Only a variable the shader's code reads; the compiler keeps unread ones in the layout.
    public static bool TryFindUsedVariableOffset(
        ReadOnlySpan<byte> bytecode, string bufferName, string variableName, out uint byteOffset) =>
        TryFindVariable(bytecode, bufferName, variableName, out byteOffset, out uint flags) && (flags & VariableUsedFlag) != 0;

    private static bool TryFindVariable(
        ReadOnlySpan<byte> bytecode, string bufferName, string variableName, out uint byteOffset, out uint flags)
    {
        byteOffset = 0;
        flags = 0;

        if (!DxbcReflection.TryFindChunk(bytecode, out ReadOnlySpan<byte> rdef)) return false;

        uint bufferCount  = DxbcReflection.ReadUInt32(rdef, 0);
        uint bufferOffset = DxbcReflection.ReadUInt32(rdef, 4);
        byte majorVersion = rdef[17];

        int variableStride = majorVersion >= 5 ? VariableEntryBytesSm5 : VariableEntryBytesSm4;

        for (uint i = 0; i < bufferCount; i++)
        {
            int entry = (int)bufferOffset + (int)i * ConstantBufferEntryBytes;
            if (entry + ConstantBufferEntryBytes > rdef.Length) return false;

            if (!DxbcReflection.ReadString(rdef, DxbcReflection.ReadUInt32(rdef, entry)).Equals(bufferName, StringComparison.Ordinal))
                continue;

            uint variableCount  = DxbcReflection.ReadUInt32(rdef, entry + 4);
            uint variableOffset = DxbcReflection.ReadUInt32(rdef, entry + 8);

            for (uint v = 0; v < variableCount; v++)
            {
                int variable = (int)variableOffset + (int)v * variableStride;
                if (variable + variableStride > rdef.Length) return false;

                if (!DxbcReflection.ReadString(rdef, DxbcReflection.ReadUInt32(rdef, variable)).Equals(variableName, StringComparison.Ordinal))
                    continue;

                byteOffset = DxbcReflection.ReadUInt32(rdef, variable + 4);
                flags      = DxbcReflection.ReadUInt32(rdef, variable + 12);
                return true;
            }

            return false;
        }

        return false;
    }
}
