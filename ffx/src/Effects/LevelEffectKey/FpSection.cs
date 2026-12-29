using System;
using System.Collections.Generic;
using System.Linq;
using System.Numerics;

namespace FfxUe5;

// Bot: Where a room places an fp entry, in FFX's field units, as FpInit (FUN_0072a7f0) copies it into the entry's
// FpPart. Rotation is in radians; the map file holds s32 angles of 0x10000 per turn, read through FFX's 4096-entry
// sine table (FUN_0072c730).
internal readonly record struct FpEntryPlacement(int Index, ushort ScriptId, Vector3 Position, Vector3 Rotation, Vector3 Scale);

// Bot: A node slot (0x10): behaviour index, keyframe layout, parameter and work blocks (program-relative). +4 is
// (keyframe count << 16 | keyframe stride); the parameter block is that many keyframes, each starting with its s32
// start time, then a 0xFFFFF000 terminator. FUN_00717010 steps to the next keyframe when the age reaches its time.
internal sealed record FpSlot(long Position, uint BehaviourIndex, uint Flags, uint DataOffset, uint WorkOffset, string Behaviour)
{
    public uint KeyframeStride => Flags & 0xFFFF;
    public uint KeyframeCount => Flags >> 16;

    public IEnumerable<long> KeyframeOffsets()
    {
        for (long keyframe = 0; keyframe < KeyframeCount; keyframe++) yield return DataOffset + KeyframeStride * keyframe;
    }
}

// Bot: A program node: +0 next node (program-relative), +0x26 slot count, slots from +0x28.
internal sealed record FpNode(long Position, IReadOnlyList<FpSlot> Slots)
{
    public const int HeaderSize = 0x28;
    public const int SlotSize = 0x10;

    public long SlotTableEnd => Position + HeaderSize + SlotSize * Slots.Count;
}

// Bot: A room-local fp program: nodes linked by their +0 offset, up to one whose own link is 0.
internal sealed class FpProgram
{
    public const int HeaderSize = 0x10;
    private const int MaxNodes = 256;

    public FpProgram(int index, byte[] section, long start, long end, FpBehaviourNames behaviours)
    {
        Index = index;
        Bytes = FpBytes.Slice(section, start, end);
        BehaviourListOffset = FpBytes.U32(section, start + 8);
        NodeListOffset = FpBytes.U32(section, start + 0xC);
        Nodes = ReadNodes(behaviours);
    }

    public int Index { get; }
    public byte[] Bytes { get; }
    public uint BehaviourListOffset { get; }
    public uint NodeListOffset { get; }
    public IReadOnlyList<FpNode> Nodes { get; }

    public IEnumerable<FpSlot> Slots() => Nodes.SelectMany(node => node.Slots);

    public IEnumerable<string> BehaviourChain() => Slots().Select(slot => slot.Behaviour);

    private List<FpNode> ReadNodes(FpBehaviourNames behaviours)
    {
        var nodes = new List<FpNode>();
        long position = HeaderSize;
        while (position >= 0 && position < Bytes.Length - FpNode.HeaderSize && nodes.Count < MaxNodes)
        {
            int slotCount = Math.Max(0, (int)FpBytes.I16(Bytes, position + 0x26));
            var slots = new List<FpSlot>();
            for (int slot = 0; slot < slotCount; slot++)
            {
                long slotPosition = position + FpNode.HeaderSize + FpNode.SlotSize * slot;
                if (slotPosition + FpNode.SlotSize > Bytes.Length) break;
                uint behaviour = FpBytes.U32(Bytes, slotPosition);
                slots.Add(new FpSlot(slotPosition, behaviour, FpBytes.U32(Bytes, slotPosition + 4),
                                     FpBytes.U32(Bytes, slotPosition + 8), FpBytes.U32(Bytes, slotPosition + 0xC),
                                     behaviours.NameOf(behaviour)));
            }
            nodes.Add(new FpNode(position, slots));

            long next = FpBytes.U32(Bytes, position);
            if (next == 0 || next + 4 > Bytes.Length) break;
            if (FpBytes.U32(Bytes, next) == 0) break;
            position = next;
        }
        return nodes;
    }
}

// Bot: Every block start in an fp section, so a referenced block can be sliced to the next one.
internal sealed class FpSectionLayout
{
    private readonly long[] _starts;

    public FpSectionLayout(IEnumerable<long> starts, int length)
    {
        _starts = starts.Where(s => s > 0 && s <= length).Append(length).Distinct().Order().ToArray();
    }

    public long EndOf(long start)
    {
        foreach (long candidate in _starts) if (candidate > start) return candidate;
        return start;
    }
}

// Bot: The fp section of a MAP1 map file (section offset at file +0x38): counts at +4..+0xC, table offsets at
// +0x10..+0x1C, entries from +0x20 with stride 0x50 (position f32x3 +0, rotation s32x3 +0x10, scale f32x3 +0x20,
// program index +0x34, script ID +0x44).
internal sealed class FpSection
{
    private const int MapSectionTable = 0x10;
    private const int MapSectionCount = 0x1C;
    private const int FpSectionSlot   = 0x38;
    private const int EntriesStart    = 0x20;
    private const int EntryStride     = 0x50;
    private const int EntryProgram    = 0x34;
    private const int EntryRotation   = 0x10;
    private const int EntryScale      = 0x20;
    private const int EntryScriptId   = 0x44;
    private const float RadiansPerAngleUnit = MathF.Tau / 0x10000;
    private const int ModelStride     = 0x20;
    private const int VertexSetStride = 8;

    private FpSection(byte[] data, FpBehaviourNames behaviours)
    {
        Data = data;
        EntryCount = FpBytes.U16(data, 4);
        int programCount = FpBytes.U16(data, 6);
        ModelCount = FpBytes.U16(data, 8);
        ShapeCount = FpBytes.U16(data, 10);
        VertexSetCount = FpBytes.U16(data, 12);
        uint programTable = FpBytes.U32(data, 0x10);
        ModelTable = FpBytes.U32(data, 0x14);
        uint shapeTable = FpBytes.U32(data, 0x18);
        VertexSetTable = FpBytes.U32(data, 0x1C);

        long[] programOffsets = Enumerable.Range(0, programCount).Select(i => (long)FpBytes.U32(data, programTable + 4L * i)).ToArray();
        ShapeOffsets = Enumerable.Range(0, ShapeCount).Select(i => (long)FpBytes.U32(data, shapeTable + 4L * i)).ToArray();

        var starts = new List<long> { programTable, ModelTable, shapeTable, VertexSetTable, EntriesStart + EntryStride * (long)EntryCount };
        starts.AddRange(programOffsets);
        starts.AddRange(ShapeOffsets);
        for (int model = 0; model < ModelCount; model++)
            for (int block = 0; block < 3; block++) starts.Add(FpBytes.U32(data, ModelTable + ModelStride * (long)model + 0x14 + 4 * block));
        for (int set = 0; set < VertexSetCount; set++) starts.Add(FpBytes.U32(data, VertexSetTable + VertexSetStride * (long)set + 4));
        Layout = new FpSectionLayout(starts, data.Length);

        EntryPrograms = Enumerable.Range(0, EntryCount).Select(i => FpBytes.U32(data, EntriesStart + EntryStride * (long)i + EntryProgram)).ToArray();
        Programs = programOffsets.Select((start, i) => new FpProgram(i, data, start, Layout.EndOf(start), behaviours)).ToArray();
    }

    public byte[] Data { get; }
    public int EntryCount { get; }
    public int ModelCount { get; }
    public int ShapeCount { get; }
    public int VertexSetCount { get; }
    public uint ModelTable { get; }
    public uint VertexSetTable { get; }
    public long[] ShapeOffsets { get; }
    public FpSectionLayout Layout { get; }
    public uint[] EntryPrograms { get; }
    public FpProgram[] Programs { get; }

    // Bot: Null for a map file with no fp section.
    public static FpSection? FromMapFile(ReadOnlySpan<byte> file, FpBehaviourNames behaviours)
    {
        if (file.Length < 4 || !file[..4].SequenceEqual("MAP1"u8)) return null;
        long start = FpBytes.U32(file, FpSectionSlot);
        if (start == 0) return null;

        long end = file.Length;
        for (int section = 0; section < MapSectionCount; section++)
        {
            long sectionStart = FpBytes.U32(file, MapSectionTable + 4 * section);
            if (sectionStart > start) end = Math.Min(end, sectionStart);
        }
        byte[] data = FpBytes.Slice(file, start, end);
        return data.Length >= 0x20 ? new FpSection(data, behaviours) : null;
    }

    public FpEntryPlacement PlacementOf(int index)
    {
        long entry = EntriesStart + EntryStride * (long)index;
        return new FpEntryPlacement(index, FpBytes.U16(Data, entry + EntryScriptId), FloatsAt(entry), AngleAt(entry + EntryRotation),
                                    FloatsAt(entry + EntryScale));
    }

    private Vector3 FloatsAt(long position)
        => new(BitConverter.Int32BitsToSingle(FpBytes.I32(Data, position)),
               BitConverter.Int32BitsToSingle(FpBytes.I32(Data, position + 4)),
               BitConverter.Int32BitsToSingle(FpBytes.I32(Data, position + 8)));

    private Vector3 AngleAt(long position)
        => new Vector3(FpBytes.I32(Data, position), FpBytes.I32(Data, position + 4), FpBytes.I32(Data, position + 8)) * RadiansPerAngleUnit;

    public byte[] ModelRecord(long index) => FpBytes.Slice(Data, ModelTable + ModelStride * index, ModelTable + ModelStride * index + ModelStride);

    public byte[] VertexSetRecord(long index) => FpBytes.Slice(Data, VertexSetTable + VertexSetStride * index, VertexSetTable + VertexSetStride * index + VertexSetStride);
}
