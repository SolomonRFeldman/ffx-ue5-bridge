using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: One MGRP read from disk. Its pointers are stored as addresses from the base at +0x00, so they are rebased onto
// our buffer once, and its banks then read like a loaded one's. The banks' addresses are valid until Dispose; their
// clip bytes are copies.
internal sealed unsafe class MotionFile : IDisposable
{
    private const int MgrpBase      = 0x00;
    private const int MgrpMseqCount = 0x04;
    private const int MgrpMseqs     = 0x0C;
    private const int MseqStride    = 0x14;

    private const int MseqModelId       = 0x04;
    private const int MseqSequenceCount = 0x08;
    private const int MseqClipCount     = 0x0A;
    private const int MseqSequences     = 0x0C;
    private const int MseqClips         = 0x10;

    private const int EntryStride   = 0x10;
    private const int EntryPointerA = 0x08;
    private const int EntryPointerB = 0x0C;

    private byte* _data;

    public List<MotionBank> Banks { get; } = new();

    private MotionFile(byte* data) => _data = data;

    // Bot: Null for FFX's empty slot.
    public static MotionFile? Read(int module, int index)
    {
        byte* data = CdFiles.Read(CdFiles.Path(module, index), out _);
        if (data == null) return null;

        MotionFile file = new(data);
        file.Rebase();
        file.ReadBanks();
        return file;
    }

    public void Dispose()
    {
        if (_data == null) return;
        NativeMemory.AlignedFree(_data);
        _data = null;
    }

    private void Rebase()
    {
        int storedBase = Int(MgrpBase);
        int shift      = (int)(nint)_data - storedBase;
        foreach (int field in PointerFields(storedBase)) *(int*)(_data + field) += shift;
    }

    // Bot: The file offset of every pointer the banks are read through.
    private List<int> PointerFields(int storedBase)
    {
        List<int> fields = new() { MgrpMseqs };
        int mseqs = Int(MgrpMseqs) - storedBase;
        for (int i = 0; i < Int(MgrpMseqCount); i++)
        {
            int mseq = mseqs + i * MseqStride;
            AddArray(fields, mseq + MseqSequences, Short(mseq + MseqSequenceCount), storedBase);
            AddArray(fields, mseq + MseqClips,     Short(mseq + MseqClipCount),     storedBase);
        }

        return fields;
    }

    private void AddArray(List<int> fields, int arrayField, int count, int storedBase)
    {
        if (count == 0) return;

        fields.Add(arrayField);
        int entries = Int(arrayField) - storedBase;
        for (int entry = entries; entry < entries + count * EntryStride; entry += EntryStride)
        {
            fields.Add(entry + EntryPointerA);
            fields.Add(entry + EntryPointerB);
        }
    }

    private int Int(int offset) => *(int*)(_data + offset);

    private int Short(int offset) => *(short*)(_data + offset);

    private void ReadBanks()
    {
        int   count = *(int*)(_data + MgrpMseqCount);
        byte* mseqs = (byte*)*(int*)(_data + MgrpMseqs);

        for (int i = 0; i < count; i++)
        {
            nint  mseq    = (nint)(mseqs + i * MseqStride);
            short modelId = *(short*)(mseq + MseqModelId);
            Banks.Add(MotionBankReader.ReadBank(new RegisteredMseq(mseq, modelId, (nint)_data)));
        }
    }
}
