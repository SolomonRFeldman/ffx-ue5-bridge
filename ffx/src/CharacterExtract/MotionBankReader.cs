using System.Collections.Generic;

using Fahrenheit;

namespace FfxUe5;

internal readonly record struct RegisteredMseq(nint Mseq, short ModelId, nint Mgrp);

internal sealed record MotionBank(nint Mseq, short ModelId, List<MotionClip> Clips, List<string> Errors);

// Bot: Jump names one of Labels, each an offset into Script.
internal sealed record MotionSequence(ushort MotionId, nint Labels, nint Script);

// Bot: Walks FFX's registry of loaded motion files, read-only and hook-free. SG:AddMseq (0x836D30)
// fills the MSEQ table (100 slots, stride 0x14: MSEQ, model id, ..., owning MGRP at +0x10).
internal static unsafe class MotionBankReader
{
    public  const int  MseqSlotCount   = 100;

    private const nint MseqTableRva    = 0xF00A08;
    private const int  MseqSlotStride  = 0x14;
    private const int  MseqSlotModelId = 0x04;
    private const int  MseqSlotMgrp    = 0x10;

    private const int MseqSequenceCount = 0x08;
    private const int MseqClipCount     = 0x0A;
    private const int MseqSequences     = 0x0C;
    private const int MseqClips         = 0x10;

    private const int SequenceMotionId = 0x00;
    private const int SequenceLabels   = 0x08;
    private const int SequenceScript   = 0x0C;

    private const int EntryStride = 0x10;
    private const int ClipMarkers = 0x08;
    private const int ClipRecord  = 0x0C;

    public static List<RegisteredMseq> ReadRegistry()
    {
        List<RegisteredMseq> registered = new();

        for (int slot = 0; slot < MseqSlotCount; ++slot)
        {
            RegisteredMseq entry = ReadSlot(slot);
            if (entry.Mseq != 0) registered.Add(entry);
        }

        return registered;
    }

    // Bot: One registry slot as FFX holds it; Mseq is 0 while the slot is free.
    public static RegisteredMseq ReadSlot(int slot)
    {
        byte* entry = FhUtil.ptr_at<byte>(MseqTableRva) + slot * MseqSlotStride;
        return new RegisteredMseq(*(nint*)entry, *(short*)(entry + MseqSlotModelId), *(nint*)(entry + MseqSlotMgrp));
    }

    public static MotionBank ReadBank(RegisteredMseq registered)
    {
        nint mseq = registered.Mseq;
        MotionBank bank = new(mseq, registered.ModelId, new(), new());

        ReadClips(bank, *(nint*)(mseq + MseqClips), *(short*)(mseq + MseqClipCount));
        return bank;
    }

    public static List<MotionSequence> ReadSequences(nint mseq)
    {
        List<MotionSequence> sequences = new();

        short count   = *(short*)(mseq + MseqSequenceCount);
        nint  entries = *(nint*)(mseq + MseqSequences);
        for (int index = 0; index < count; ++index)
        {
            sequences.Add(ReadSequence(entries + index * EntryStride));
        }

        return sequences;
    }

    public static MotionSequence ReadSequence(nint entry)
        => new(*(ushort*)(entry + SequenceMotionId), *(nint*)(entry + SequenceLabels), *(nint*)(entry + SequenceScript));

    public static int FindClipIndex(nint mseq, nint record)
    {
        short clipCount = *(short*)(mseq + MseqClipCount);
        nint  entries   = *(nint*)(mseq + MseqClips);
        for (int index = 0; index < clipCount; ++index)
        {
            if (*(nint*)(entries + index * EntryStride + ClipRecord) == record) return index;
        }

        return -1;
    }

    public static int ReadClipFrames(nint mseq, int clipIndex)
    {
        nint entries = *(nint*)(mseq + MseqClips);
        return (*(MotionClipHeader**)(entries + clipIndex * EntryStride + ClipRecord))->Frames;
    }

    private static void ReadClips(MotionBank bank, nint entries, short count)
    {
        for (int index = 0; index < count; ++index)
        {
            nint entry  = entries + index * EntryStride;
            nint record = *(nint*)(entry + ClipRecord);

            if (MotionClipReader.TryRead(index, record, *(nint*)(entry + ClipMarkers), out MotionClip? clip, out string error))
                bank.Clips.Add(clip!);
            else
                bank.Errors.Add($"clip {index} at 0x{record:X}: {error}");
        }
    }
}
