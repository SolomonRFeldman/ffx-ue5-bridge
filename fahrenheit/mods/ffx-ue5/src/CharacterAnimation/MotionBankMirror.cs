using System;
using System.Collections.Generic;
using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Mirrors the banks in FFX's MSEQ table into the bank store, keyed by bank key, each bank's motion
// ids, and its clip records exactly as FFX holds them ('FXMB' v2). Read by the plugin's FFXMotionBankMirror.h.
internal sealed class MotionBankMirror
{
    public const string StoreName = "FFX_UE5_MotionBanks";

    private const uint Magic   = 0x424D5846; // 'FXMB'
    private const uint Version = 2;

    private readonly FhLogger         _logger;
    private readonly MirrorStore      _store = new(StoreName);
    private readonly RegisteredMseq[] _mirrored = new RegisteredMseq[MotionBankReader.MseqSlotCount];
    private readonly string?[]        _keys = new string?[MotionBankReader.MseqSlotCount];

    public MotionBankMirror(FhLogger logger) => _logger = logger;

    public bool IsOpen => _store.IsOpen;

    public void Open() => _store.Open(_logger);

    public void Sync()
    {
        for (int slot = 0; slot < MotionBankReader.MseqSlotCount; slot++)
        {
            RegisteredMseq current = MotionBankReader.ReadSlot(slot);
            if (current == _mirrored[slot]) continue;

            Release(slot);
            if (current.Mseq != 0) Publish(slot, current);
            _mirrored[slot] = current;
        }

        _store.Commit();
    }

    // Bot: The registration hook records a bank's identity before FFX fills its slot.
    private void Publish(int slot, RegisteredMseq registered)
    {
        string     key  = MotionBankIdentities.Get(registered.Mgrp).KeyFor(registered.ModelId);
        MotionBank bank = MotionBankReader.ReadBank(registered);

        foreach (string error in bank.Errors) _logger.Error($"[motion-bank-mirror] {key}: {error}");

        _store.Publish(key, Serialize(bank));
        _keys[slot] = key;
    }

    // Bot: A bank stays mirrored while any MSEQ slot still holds it.
    private void Release(int slot)
    {
        string? key = _keys[slot];
        _keys[slot] = null;

        if (key != null && Array.IndexOf(_keys, key) < 0) _store.Withdraw(key);
    }

    private static byte[] Serialize(MotionBank bank)
    {
        using MemoryStream stream = new();
        using BinaryWriter writer = new(stream);

        writer.Write(Magic);
        writer.Write(Version);
        writer.Write((int)bank.ModelId);
        writer.Write(bank.Clips.Count);

        List<MotionSequence> motions = MotionBankReader.ReadSequences(bank.Mseq);
        writer.Write(motions.Count);
        foreach (MotionSequence motion in motions) writer.Write(CharacterMotionNames.GlobalId(bank.ModelId, motion.MotionId));

        foreach (MotionClip clip in bank.Clips)
        {
            writer.Write(clip.Index);
            writer.Write(clip.Bytes.Length);
            writer.Write(clip.Bytes);
        }

        writer.Flush();
        return stream.ToArray();
    }
}
