using System;
using System.Buffers.Binary;

namespace FfxUe5;

// Detects alpha testing: D3D11 has no fixed-function alpha test, so cutout materials compile
// clip()/discard into the bytecode, leaving a definitive DISCARD opcode.
internal static class DxbcShaderAnalysis
{
    private const uint FourCcDxbc = 0x43425844; // 'DXBC'
    private const uint FourCcShdr = 0x52444853; // 'SHDR' - shader model 4
    private const uint FourCcShex = 0x58454853; // 'SHEX' - shader model 5

    private const int ContainerHeaderBytes = 0x20;

    private const uint OpcodeDiscard = 13;

    private const uint OpcodeCustomData = 202;

    public static bool ContainsDiscard(ReadOnlySpan<byte> bytecode)
    {
        if (!TryFindShaderChunk(bytecode, out ReadOnlySpan<byte> chunk)) return false;

        int dwordCount = chunk.Length / 4;
        int index = 2;

        while (index < dwordCount)
        {
            uint token = ReadDword(chunk, index);
            uint opcode = token & 0x7FF;

            if (opcode == OpcodeDiscard) return true;

            int length;
            if (opcode == OpcodeCustomData)
            {
                if (index + 1 >= dwordCount) break;
                length = (int)ReadDword(chunk, index + 1);
            }
            else
            {
                length = (int)((token >> 24) & 0x1F);
            }

            if (length <= 0) break;
            index += length;
        }

        return false;
    }

    private static bool TryFindShaderChunk(ReadOnlySpan<byte> bytecode, out ReadOnlySpan<byte> chunk)
    {
        chunk = default;

        if (bytecode.Length < ContainerHeaderBytes) return false;
        if (BinaryPrimitives.ReadUInt32LittleEndian(bytecode) != FourCcDxbc) return false;

        uint chunkCount = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[0x1C..]);
        int chunkTableEnd = ContainerHeaderBytes + (int)chunkCount * 4;
        if (chunkCount == 0 || chunkTableEnd > bytecode.Length) return false;

        for (int i = 0; i < chunkCount; i++)
        {
            uint chunkOffset = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[(ContainerHeaderBytes + i * 4)..]);
            if (chunkOffset + 8 > (uint)bytecode.Length) continue;

            uint fourCc = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[(int)chunkOffset..]);
            if (fourCc != FourCcShdr && fourCc != FourCcShex) continue;

            uint chunkSize = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[(int)(chunkOffset + 4)..]);
            int payloadStart = (int)chunkOffset + 8;
            if (payloadStart + chunkSize > bytecode.Length) return false;

            chunk = bytecode.Slice(payloadStart, (int)chunkSize);
            return true;
        }

        return false;
    }

    private static uint ReadDword(ReadOnlySpan<byte> data, int dwordIndex) =>
        BinaryPrimitives.ReadUInt32LittleEndian(data[(dwordIndex * 4)..]);
}
