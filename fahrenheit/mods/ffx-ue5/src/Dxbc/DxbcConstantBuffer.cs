using System;
using System.Buffers.Binary;

namespace FfxUe5;

// Locates a named constant-buffer variable via a shader's DXBC reflection chunk. Offsets differ
// per shader variant, so they are read per shader rather than assumed.
internal static class DxbcConstantBuffer
{
    private const uint FourCcDxbc = 0x43425844; // 'DXBC'
    private const uint FourCcRdef = 0x46454452; // 'RDEF'

    private const int ContainerHeaderBytes = 0x20;

    private const int ConstantBufferEntryBytes = 28;
    private const int VariableEntryBytesSm4 = 24;
    private const int VariableEntryBytesSm5 = 40;

    public static bool TryFindVariableOffset(
        ReadOnlySpan<byte> bytecode, string bufferName, string variableName, out uint byteOffset)
    {
        byteOffset = 0;

        if (!TryFindRdefChunk(bytecode, out ReadOnlySpan<byte> rdef)) return false;
        if (rdef.Length < 28) return false;

        uint bufferCount  = ReadUInt32(rdef, 0);
        uint bufferOffset = ReadUInt32(rdef, 4);
        byte majorVersion = rdef[17];

        int variableStride = majorVersion >= 5 ? VariableEntryBytesSm5 : VariableEntryBytesSm4;

        for (uint i = 0; i < bufferCount; i++)
        {
            int entry = (int)bufferOffset + (int)i * ConstantBufferEntryBytes;
            if (entry + ConstantBufferEntryBytes > rdef.Length) return false;

            if (!ReadString(rdef, ReadUInt32(rdef, entry)).Equals(bufferName, StringComparison.Ordinal))
                continue;

            uint variableCount  = ReadUInt32(rdef, entry + 4);
            uint variableOffset = ReadUInt32(rdef, entry + 8);

            for (uint v = 0; v < variableCount; v++)
            {
                int variable = (int)variableOffset + (int)v * variableStride;
                if (variable + variableStride > rdef.Length) return false;

                if (!ReadString(rdef, ReadUInt32(rdef, variable)).Equals(variableName, StringComparison.Ordinal))
                    continue;

                byteOffset = ReadUInt32(rdef, variable + 4);
                return true;
            }

            return false;
        }

        return false;
    }

    private static bool TryFindRdefChunk(ReadOnlySpan<byte> bytecode, out ReadOnlySpan<byte> chunk)
    {
        chunk = default;

        if (bytecode.Length < ContainerHeaderBytes) return false;
        if (BinaryPrimitives.ReadUInt32LittleEndian(bytecode) != FourCcDxbc) return false;

        uint chunkCount = ReadUInt32(bytecode, 0x1C);
        if (ContainerHeaderBytes + (int)chunkCount * 4 > bytecode.Length) return false;

        for (uint i = 0; i < chunkCount; i++)
        {
            uint offset = ReadUInt32(bytecode, ContainerHeaderBytes + (int)i * 4);
            if (offset + 8 > bytecode.Length) continue;
            if (ReadUInt32(bytecode, (int)offset) != FourCcRdef) continue;

            uint size = ReadUInt32(bytecode, (int)offset + 4);
            if (offset + 8 + size > bytecode.Length) return false;

            chunk = bytecode.Slice((int)offset + 8, (int)size);
            return true;
        }

        return false;
    }

    private static uint ReadUInt32(ReadOnlySpan<byte> data, int offset) =>
        BinaryPrimitives.ReadUInt32LittleEndian(data[offset..]);

    private static string ReadString(ReadOnlySpan<byte> data, uint offset)
    {
        if (offset >= data.Length) return string.Empty;

        ReadOnlySpan<byte> tail = data[(int)offset..];
        int end = tail.IndexOf((byte)0);
        return System.Text.Encoding.ASCII.GetString(end < 0 ? tail : tail[..end]);
    }
}
