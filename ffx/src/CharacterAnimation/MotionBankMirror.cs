using System;
using System.Linq;

using Fahrenheit;

namespace FfxUe5;

// Bot: A piece of the store ffx.motion-banks: a bank's motion ids, and its clip records exactly as FFX holds them.
internal readonly record struct MirroredMotionBank(int[] MotionIds, MirroredMotionClip[] Clips);
internal readonly record struct MirroredMotionClip(int Index, byte[] Record);

// Bot: The store ffx.motion-banks, read by the plugin's FFXMotionBankMirror.h: the banks in FFX's MSEQ table, by bank key.
internal sealed class MotionBankMirror
{
    private readonly FhLogger _logger;
    private readonly StoreSender<MirroredMotionBank> _store = Ue5Channels.SendStore<MirroredMotionBank>("ffx.motion-banks");
    private readonly RegisteredMseq[] _mirrored = new RegisteredMseq[MotionBankReader.MseqSlotCount];
    private readonly string?[]        _keys = new string?[MotionBankReader.MseqSlotCount];

    public MotionBankMirror(FhLogger logger) => _logger = logger;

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
    }

    // Bot: The registration hook records a bank's identity before FFX fills its slot.
    private void Publish(int slot, RegisteredMseq registered)
    {
        string     key  = MotionBankIdentities.Get(registered.Mgrp).KeyFor(registered.ModelId);
        MotionBank bank = MotionBankReader.ReadBank(registered);

        foreach (string error in bank.Errors) _logger.Error($"[motion-bank-mirror] {key}: {error}");

        _store.Set(key, Mirror(bank));
        _keys[slot] = key;
    }

    // Bot: A bank stays mirrored while any MSEQ slot still holds it.
    private void Release(int slot)
    {
        string? key = _keys[slot];
        _keys[slot] = null;

        if (key != null && Array.IndexOf(_keys, key) < 0) _store.Remove(key);
    }

    private static MirroredMotionBank Mirror(MotionBank bank) => new(
        [.. MotionBankReader.ReadSequences(bank.Mseq).Select(motion => (int)CharacterMotionNames.GlobalId(bank.ModelId, motion.MotionId))],
        [.. bank.Clips.Select(clip => new MirroredMotionClip(clip.Index, clip.Bytes))]);
}
