using System.Collections.Concurrent;

namespace FfxUe5;

// Bot: How SG:Add MGRP (FUN_00836c90) was asked to register a motion file.
internal enum MotionBankKind : short
{
    // Bot: A model's own file, loaded as resource (2, group << 16 | model).
    ModelOwned = 0,
    // Bot: "[EventMotionGroup n]": file room * 0x12 + 3 + n of the room's file block (FUN_0082a6e0).
    RoomEventGroup = 1,
    // Bot: "regmot", one resident multi-model file (FUN_0079ccf0).
    Resident = 2,
}

// Bot: FFX's own identity for a motion file, stable across sessions. Room is only meaningful for
// RoomEventGroup, and FFX does not keep it, so it is captured when the file registers.
internal readonly record struct MotionBankIdentity(MotionBankKind Kind, short Group, int Owner, ushort Room)
{
    // Bot: Names one MSEQ (one model's bank) inside the file.
    public string KeyFor(short modelId) => Kind switch
    {
        MotionBankKind.ModelOwned     => $"m{(ushort)modelId:X4}_g{Group}",
        MotionBankKind.RoomEventGroup => $"m{(ushort)modelId:X4}_room{Room}_emg{Group}",
        MotionBankKind.Resident       => $"m{(ushort)modelId:X4}_regmot",
        _                             => $"m{(ushort)modelId:X4}_kind{(short)Kind}_g{Group}",
    };
}

// Bot: Identities of every MGRP registered since the mod loaded, keyed by file address. Filled from
// the registration hook, which may run on the loader's completion thread.
internal static class MotionBankIdentities
{
    private static readonly ConcurrentDictionary<nint, MotionBankIdentity> ByMgrp = new();

    public static void Record(nint mgrp, MotionBankIdentity identity) => ByMgrp[mgrp] = identity;

    public static MotionBankIdentity Get(nint mgrp) => ByMgrp[mgrp];
}
