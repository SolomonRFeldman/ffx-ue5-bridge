using System;
using System.Buffers.Binary;

namespace FfxUe5;

// Bot: The reflection (RDEF) chunk of a shader's DXBC container, and the reads its tables are made of.
internal static class DxbcReflection
{
    private const uint FourCcDxbc = 0x43425844; // 'DXBC'
    private const uint FourCcRdef = 0x46454452; // 'RDEF'

    private const int ContainerHeaderBytes = 0x20;

    // Bot: The RDEF header: constant buffer count and offset, then bound resource count and offset.
    public const int HeaderBytes = 28;

    public static bool TryFindChunk(ReadOnlySpan<byte> bytecode, out ReadOnlySpan<byte> rdef)
    {
        rdef = default;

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

            rdef = bytecode.Slice((int)offset + 8, (int)size);
            return rdef.Length >= HeaderBytes;
        }

        return false;
    }

    public static uint ReadUInt32(ReadOnlySpan<byte> data, int offset) =>
        BinaryPrimitives.ReadUInt32LittleEndian(data[offset..]);

    public static string ReadString(ReadOnlySpan<byte> data, uint offset)
    {
        if (offset >= data.Length) return string.Empty;

        ReadOnlySpan<byte> tail = data[(int)offset..];
        int end = tail.IndexOf((byte)0);
        return System.Text.Encoding.ASCII.GetString(end < 0 ? tail : tail[..end]);
    }
}
