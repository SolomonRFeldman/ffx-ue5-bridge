using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Text;

namespace FfxUe5;

internal sealed class DxbcOutputElement
{
    public required string SemanticName   { get; init; }
    public required uint   SemanticIndex  { get; init; }

    // Bot: Vertex-to-geometry linkage is by register, not by semantic.
    public required uint   Register       { get; init; }

    public required byte StartComponent { get; init; }
    public required byte ComponentCount { get; init; }
}

// Bot: Parses a shader's output-signature chunk ("OSGN"/"OSG5") out of its DXBC container.
internal static class DxbcOutputSignature
{
    private const uint FourCcDxbc = 0x43425844; // 'DXBC' little-endian
    private const uint FourCcOsgn = 0x4E47534F; // 'OSGN'
    private const uint FourCcOsg5 = 0x3547534F; // 'OSG5'

    private const int ContainerHeaderBytes = 0x20; // magic + digest + version + size + chunk count
    private const int OsgnElementBytes = 24;
    private const int Osg5ElementBytes = 28; // OSGN element prefixed with a stream index

    public static bool TryParse(ReadOnlySpan<byte> bytecode, out List<DxbcOutputElement> elements, out string failureReason)
    {
        elements = new List<DxbcOutputElement>();
        failureReason = "";

        if (bytecode.Length < ContainerHeaderBytes)
        {
            failureReason = $"bytecode too short ({bytecode.Length} bytes)";
            return false;
        }

        if (BinaryPrimitives.ReadUInt32LittleEndian(bytecode) != FourCcDxbc)
        {
            failureReason = "missing DXBC magic";
            return false;
        }

        uint chunkCount = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[0x1C..]);
        int chunkTableEnd = ContainerHeaderBytes + (int)chunkCount * 4;
        if (chunkCount == 0 || chunkTableEnd > bytecode.Length)
        {
            failureReason = $"bad chunk table (count={chunkCount})";
            return false;
        }

        for (int i = 0; i < chunkCount; i++)
        {
            uint chunkOffset = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[(ContainerHeaderBytes + i * 4)..]);
            if (chunkOffset + 8 > (uint)bytecode.Length) continue;

            uint fourCc    = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[(int)chunkOffset..]);
            uint chunkSize = BinaryPrimitives.ReadUInt32LittleEndian(bytecode[(int)(chunkOffset + 4)..]);

            if (fourCc != FourCcOsgn && fourCc != FourCcOsg5) continue;

            int payloadStart = (int)chunkOffset + 8;
            if (payloadStart + chunkSize > bytecode.Length)
            {
                failureReason = "output signature chunk overruns container";
                return false;
            }

            return TryParseSignatureChunk(
                bytecode.Slice(payloadStart, (int)chunkSize),
                fourCc == FourCcOsg5 ? Osg5ElementBytes : OsgnElementBytes,
                fourCc == FourCcOsg5,
                out elements,
                out failureReason);
        }

        failureReason = "no OSGN/OSG5 chunk present";
        return false;
    }

    private static bool TryParseSignatureChunk(
        ReadOnlySpan<byte> payload,
        int elementBytes,
        bool hasLeadingStreamIndex,
        out List<DxbcOutputElement> elements,
        out string failureReason)
    {
        elements = new List<DxbcOutputElement>();
        failureReason = "";

        if (payload.Length < 8)
        {
            failureReason = "signature chunk shorter than its header";
            return false;
        }

        uint elementCount = BinaryPrimitives.ReadUInt32LittleEndian(payload);
        int tableStart = 8;
        if (tableStart + (long)elementCount * elementBytes > payload.Length)
        {
            failureReason = $"signature declares {elementCount} elements but chunk is {payload.Length} bytes";
            return false;
        }

        for (int i = 0; i < elementCount; i++)
        {
            ReadOnlySpan<byte> element = payload.Slice(tableStart + i * elementBytes, elementBytes);
            int fieldBase = hasLeadingStreamIndex ? 4 : 0;

            uint nameOffset      = BinaryPrimitives.ReadUInt32LittleEndian(element[fieldBase..]);
            uint semanticIndex   = BinaryPrimitives.ReadUInt32LittleEndian(element[(fieldBase + 4)..]);
            uint registerIndex   = BinaryPrimitives.ReadUInt32LittleEndian(element[(fieldBase + 16)..]);
            byte declaredMask    = element[fieldBase + 20];
            byte neverWrittenMask = element[fieldBase + 21];

            if (!TryReadNullTerminatedAscii(payload, nameOffset, out string semanticName))
            {
                failureReason = $"element {i} has an out-of-range semantic name offset ({nameOffset})";
                return false;
            }

            byte writtenMask = (byte)(declaredMask & ~neverWrittenMask & 0xF);
            if (writtenMask == 0) continue;

            if (!TryPackContiguous(writtenMask, out byte startComponent, out byte componentCount))
            {
                failureReason = $"element {i} ({semanticName}) writes a non-contiguous component mask 0x{writtenMask:X}";
                return false;
            }

            elements.Add(new DxbcOutputElement
            {
                SemanticName    = semanticName,
                SemanticIndex   = semanticIndex,
                Register        = registerIndex,
                StartComponent  = startComponent,
                ComponentCount  = componentCount,
            });
        }

        return true;
    }

    private static bool TryPackContiguous(byte mask, out byte startComponent, out byte componentCount)
    {
        startComponent = 0;
        componentCount = 0;

        int first = -1;
        int last = -1;
        for (int bit = 0; bit < 4; bit++)
        {
            if ((mask & (1 << bit)) == 0) continue;
            if (first < 0) first = bit;
            last = bit;
        }

        if (first < 0) return false;

        int span = last - first + 1;
        if (System.Numerics.BitOperations.PopCount(mask) != span) return false;

        startComponent = (byte)first;
        componentCount = (byte)span;
        return true;
    }

    private static bool TryReadNullTerminatedAscii(ReadOnlySpan<byte> payload, uint offset, out string value)
    {
        value = "";
        if (offset >= (uint)payload.Length) return false;

        int end = (int)offset;
        while (end < payload.Length && payload[end] != 0) end++;
        if (end >= payload.Length) return false;

        value = Encoding.ASCII.GetString(payload[(int)offset..end]);
        return true;
    }
}
