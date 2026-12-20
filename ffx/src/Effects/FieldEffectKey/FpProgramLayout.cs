using System;
using System.Collections.Generic;
using System.Linq;

namespace FfxUe5;

// Bot: Which bytes of a program some structure claims; the rest are padding or authoring noise and are zeroed out of
// the key. Node header +0x04 (an editor table's offset) and +0x08 are never read by the loader or interpreter
// (FUN_007120f0, FUN_007123c0, FUN_00716770, FUN_00717010, FUN_00712d90, FUN_007168f0); +0x08 holds uninitialised
// authoring-tool memory. Behaviour and node lists are a u32 count then u32 entries. A work block keeps only the
// words its behaviour reads.
internal sealed class FpProgramLayout
{
    private const int NoiseOffset = 0x04;
    private const int NoiseSize   = 8;

    private readonly bool[] _claimed;
    private readonly List<long> _noise = new();

    public FpProgramLayout(FpProgram program)
    {
        int length = program.Bytes.Length;
        _claimed = new bool[length];
        Claim(0, FpProgram.HeaderSize);

        var knownStarts = new HashSet<long> { length, program.BehaviourListOffset, program.NodeListOffset };
        foreach (FpNode node in program.Nodes)
        {
            knownStarts.Add(node.Position);
            knownStarts.Add(node.SlotTableEnd);
            foreach (FpSlot slot in node.Slots)
            {
                knownStarts.Add(slot.DataOffset);
                knownStarts.Add(slot.WorkOffset);
            }
        }
        long[] ordered = knownStarts.Where(s => s >= 0 && s <= length).Order().ToArray();
        long EndOf(long start)
        {
            foreach (long candidate in ordered) if (candidate > start) return candidate;
            return length;
        }

        foreach (FpNode node in program.Nodes)
        {
            Claim(node.Position, FpNode.HeaderSize);
            Claim(node.Position + FpNode.HeaderSize, node.SlotTableEnd - node.Position - FpNode.HeaderSize);
            _noise.Add(node.Position + NoiseOffset);
            foreach (FpSlot slot in node.Slots)
            {
                foreach (long keyframe in slot.KeyframeOffsets()) Claim(keyframe, slot.KeyframeStride);
                Claim(slot.DataOffset + (long)slot.KeyframeCount * slot.KeyframeStride, 4);
                long workLength = Math.Min(EndOf(slot.WorkOffset) - slot.WorkOffset, 4L * FpWorkBlockUsage.WordsReadBy(slot.Behaviour));
                Claim(slot.WorkOffset, workLength);
            }
        }

        foreach (long offset in new long[] { program.BehaviourListOffset, program.NodeListOffset })
        {
            if (offset < 0 || offset > length - 4) continue;
            long count = FpBytes.U32(program.Bytes, offset);
            Claim(offset, 4 + 4 * Math.Min(count, length));
        }
    }

    public byte[] WithoutNoise(byte[] data)
    {
        byte[] canonical = data;
        foreach (long position in _noise) canonical = FpBytes.Assign(canonical, position, position + NoiseSize, new byte[NoiseSize]);
        canonical = (byte[])canonical.Clone();
        int last = -1;
        for (int position = 0; position < _claimed.Length; position++)
        {
            if (_claimed[position]) last = position;
            else if (position < canonical.Length) canonical[position] = 0;
        }
        return FpBytes.Slice(canonical, 0, last + 1);
    }

    private void Claim(long start, long length)
    {
        long end = Math.Min(start + length, _claimed.Length);
        for (long position = Math.Max(start, 0); position < end; position++) _claimed[position] = true;
    }
}
