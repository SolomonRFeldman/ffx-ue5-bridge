using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Tells of every hit FFX applies, as it does. FUN_0078f060(attacker, command serial, target, out, flags) applies
// the target's next hit of that command, a counter's too, from its hit records: 2 blocks of 0x2D8 at chr+0x774, each +0 the
// next hit, +1 the hit count, +2 the attacker, +3 the command serial, hits of 0x2C from +0x18. Poison and regen have no
// record: they call FUN_0078e230, which takes HP, themselves. Game thread only.
internal static unsafe class BattleHits
{
    private const nint ComputeHitRva    = 0x38E630;
    private const int  ChrHitRecords    = 0x774;
    private const int  HitRecordStride  = 0x2D8;
    private const int  HitRecordBlocks  = 2;
    private const int  RecordNextHit    = 0;
    private const int  RecordHitCount   = 1;
    private const int  RecordAttacker   = 2;
    private const int  RecordCommand    = 3;
    private const int  RecordHits       = 0x18;
    private const int  HitStride        = 0x2C;
    private const int  HitResult        = 0x01;
    private const int  HitDamageMask    = 0x18;
    private const int  HitHp            = 0x20;
    private const int  HitMp            = 0x24;
    private const int  HitCtb           = 0x28;
    private const uint HitApplied       = 2; // Bot: in what FUN_0078f060 returns
    private const int  ChrCommand       = 0xF5C;

    private const int  CommandFlags     = 0x1C;
    private const int  CommandElement   = 0x2D;
    private const uint TakesWeapon      = 0x40000;

    // Bot: What FUN_007afab0 gives FUN_0078e230 for poison, at the end of the poisoned one's action. Regen (FUN_007af4f0) gives others.
    private const uint PoisonPopup      = 0x82;

    [Flags]
    private enum DamageMask : ushort { Hp = 1, Mp = 2, Ctb = 4, HalvedByShell = 0x20, HalvedByProtect = 0x40, Critical = 0x100 }

    // Bot: FUN_0078e630(attacker, its Chr, target, its Chr, Command, command id, hit, ...) works a hit out into its record.
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_ComputeHit(int attacker, byte* attackerChr, int target, byte* targetChr, byte* command, int commandId, byte* hit,
                                       int* a, int* b, int* c, int* d);

    private readonly record struct Origin(int Attacker, int CommandId, ElementFlags Elements);

    private static readonly CachedCall<d_ComputeHit> ComputeHit = CachedCall<d_ComputeHit>.InFfx(ComputeHitRva);
    private static readonly CachedCall<FfxCall.d_AfterDamageProcess> ApplyHit = new(() => FfxCall.AfterDamageProcess);
    private static readonly CachedCall<FfxCall.d_MsSubHP> TakeHp = new(() => FfxCall.MsSubHP);

    private static readonly Dictionary<nint, Origin> OriginOfHit = [];
    private static bool _applying;

    // Bot: The attacker and target of a command's hits FFX is about to apply. It may start effects of their own as it does.
    public static event Action<int, int>? Applying;
    public static event Action<HitRecord>? Applied;

    public static bool Install(FhModule owner)
        => ComputeHit.Hook(owner, h_compute_hit) & ApplyHit.Hook(owner, h_apply_hit) & TakeHp.Hook(owner, h_take_hp);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private static void h_compute_hit(int attacker, byte* attackerChr, int target, byte* targetChr, byte* command, int commandId, byte* hit,
                                      int* a, int* b, int* c, int* d)
    {
        var elements = (ElementFlags)command[CommandElement];
        if ((*(uint*)(command + CommandFlags) & TakesWeapon) != 0) elements |= ((Chr*)attackerChr)->ram.elem_wpn;
        OriginOfHit[(nint)hit] = new Origin(attacker, commandId, elements);
        ComputeHit.Next(attacker, attackerChr, target, targetChr, command, commandId, hit, a, b, c, d);
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private static uint h_apply_hit(int attacker, uint command, int target, uint* result, uint flags)
    {
        // Bot: Read before the call: once a record's last hit is applied, FFX may clear the record.
        Chr* characters = Globals.Battle.player_characters;
        List<(nint Hit, HitRecord Record)> pending = characters != null && (uint)target < BattleParticipantReader.ChrCount
            ? Pending(characters, attacker, (byte)command, target) : [];

        if (pending.Count > 0) Applying?.Invoke(attacker, target);
        _applying = true;
        uint applied = ApplyHit.Next(attacker, command, target, result, flags);
        _applying = false;
        if ((applied & HitApplied) == 0) return applied;

        foreach ((nint hit, HitRecord record) in pending)
        {
            OriginOfHit.Remove(hit);
            Applied?.Invoke(record);
        }
        return applied;
    }

    private static List<(nint Hit, HitRecord Record)> Pending(Chr* characters, int attacker, byte command, int target)
    {
        List<(nint, HitRecord)> pending = [];
        byte* records = (byte*)(characters + target) + ChrHitRecords;
        for (int block = 0; block < HitRecordBlocks; block++)
        {
            byte* record = records + block * HitRecordStride;
            if (record[RecordAttacker] != (byte)attacker || record[RecordCommand] != command || record[RecordNextHit] >= record[RecordHitCount]) continue;

            byte* hit = record + RecordHits + record[RecordNextHit] * HitStride;
            pending.Add(((nint)hit, Read(characters, attacker, target, hit)));
        }
        return pending;
    }

    private static HitRecord Read(Chr* characters, int attacker, int target, byte* hit)
    {
        // Bot: What a drain gives its caster has a record FUN_0078e630 didn't fill, so it has no elements. A hit that never landed
        // may have left its own there.
        if (!OriginOfHit.TryGetValue((nint)hit, out Origin origin) || origin.Attacker != attacker)
            origin = new Origin(attacker, (uint)attacker < BattleParticipantReader.ChrCount ? *(ushort*)((byte*)(characters + attacker) + ChrCommand) : -1, ElementFlags.NONE);

        var damages = (DamageMask)(*(ushort*)(hit + HitDamageMask));
        return new HitRecord(
            target, (uint)attacker < BattleParticipantReader.ChrCount ? attacker : BattleRecord.NoChr, origin.CommandId, HitCause.Command, (HitOutcome)hit[HitResult], FfxTerms.Elements(origin.Elements),
            (damages & DamageMask.Critical) != 0, (damages & DamageMask.HalvedByProtect) != 0, (damages & DamageMask.HalvedByShell) != 0,
            (damages & DamageMask.Hp) != 0, (damages & DamageMask.Mp) != 0, (damages & DamageMask.Ctb) != 0,
            *(int*)(hit + HitHp), *(int*)(hit + HitMp), *(int*)(hit + HitCtb));
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private static void h_take_hp(int chr, Chr* character, int damage, int mpDamage, int outcome, uint mask, uint popup)
    {
        TakeHp.Next(chr, character, damage, mpDamage, outcome, mask, popup);
        if (!_applying)
            Applied?.Invoke(new HitRecord(
                chr, BattleRecord.NoChr, -1, popup == PoisonPopup ? HitCause.Poison : HitCause.Regen, HitOutcome.Landed, [],
                false, false, false, true, false, false, damage, 0, 0));
    }
}
