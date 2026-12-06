using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Keeps each hit FFX applies for the followed battle effects and the spell cast it belongs to. FUN_0078f060(attacker, command serial, target,
// out, flags) applies the target's next hit of that command and returns bit 1 when it did. A target's hit records: 2
// blocks of 0x2D8 at chr+0x774, each +0 the next hit, +1 the hit count, +2 the attacker, +3 the command serial, hits of
// 0x2C from +0x18.
internal sealed unsafe class EffectHitAttribution
{
    private const nint ApplyHitRva     = 0x38F060;
    private const uint HitApplied      = 2;
    private const int  ChrHitRecords   = 0x774;
    private const int  HitRecordStride = 0x2D8;
    private const int  HitRecordBlocks = 2;
    private const int  RecordNextHit   = 0;
    private const int  RecordHitCount  = 1;
    private const int  RecordAttacker  = 2;
    private const int  RecordCommand   = 3;
    private const int  RecordHits      = 0x18;
    private const int  HitStride       = 0x2C;
    private const int  HitOutcome      = 0x01;
    private const int  HitDamageMask   = 0x18;
    private const int  HitHp           = 0x20;
    private const int  HitMp           = 0x24;
    private const int  HitCtb          = 0x28;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate uint d_ApplyHit(uint attacker, uint command, uint target, nint result, uint flags);

    private readonly CachedCall<d_ApplyHit> _applyHit = CachedCall<d_ApplyHit>.InFfx(ApplyHitRva);

    private readonly BattleEffectRoots _roots;
    private readonly SpellCastHits _spellHits;
    private readonly List<BattleEffectRoot> _hitOwners = new();

    public EffectHitAttribution(BattleEffectRoots roots, SpellCastHits spellHits)
    {
        _roots     = roots;
        _spellHits = spellHits;
    }

    public bool Install(FhModule owner) => _applyHit.Hook(owner, h_apply_hit);

    // Bot: The battle effects a hit FFX applies belongs to. From inside an effect (ET op 0x22, skills and spells): the one
    // running. Otherwise, as for a normal attack, whose hit FUN_007b7680 applies right after starting the hit
    // effect: every followed effect started this update whose owner is that attacker and whose targets include that
    // character. An older effect may keep its owner slot (a status aura) and would collect later attacks' hits.
    private void CollectHitOwners(uint attacker, uint target, List<BattleEffectRoot> owners)
    {
        owners.Clear();
        if (_roots.TryGetRunning(out _, out BattleEffectRoot? running))
        {
            owners.Add(running);
            return;
        }
        foreach ((nint root, BattleEffectRoot effect) in _roots)
        {
            if (effect.SpawnedUpdate != _roots.Update || !BattleEffectRoots.IsLive(root, effect)) continue;
            BattleEffectOwner owner = BattleEffectOwnerReader.Read(root);
            if (owner.Attacker == attacker && Array.IndexOf(owner.Targets, (byte)target) >= 0) owners.Add(effect);
        }
    }

    // Bot: The hit it will apply is read before the call: once a record's last hit is applied, FFX may clear the record.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private uint h_apply_hit(uint attacker, uint command, uint target, nint result, uint flags)
    {
        Chr* characters = Globals.Battle.player_characters;
        if (characters == null || target >= BattleParticipantReader.ChrCount)
            return _applyHit.Next(attacker, command, target, result, flags);

        CollectHitOwners(attacker, target, _hitOwners);
        List<BattleEffectHit>? castHits = attacker < BattleParticipantReader.ChrCount ? _spellHits.OfCasting((byte)attacker) : null;
        if (_hitOwners.Count == 0 && castHits == null) return _applyHit.Next(attacker, command, target, result, flags);

        byte* records = (byte*)(characters + target) + ChrHitRecords;
        Span<BattleEffectHit> pending = stackalloc BattleEffectHit[HitRecordBlocks];
        int pendingCount = 0;
        for (int block = 0; block < HitRecordBlocks; block++)
        {
            byte* record = records + block * HitRecordStride;
            if (record[RecordAttacker] != (byte)attacker || record[RecordCommand] != (byte)command || record[RecordNextHit] >= record[RecordHitCount]) continue;

            byte* hit = record + RecordHits + record[RecordNextHit] * HitStride;
            pending[pendingCount++] = new BattleEffectHit((byte)target, (sbyte)hit[HitOutcome], *(ushort*)(hit + HitDamageMask),
                                                          *(int*)(hit + HitHp), *(int*)(hit + HitMp), *(int*)(hit + HitCtb));
        }

        uint applied = _applyHit.Next(attacker, command, target, result, flags);
        if ((applied & HitApplied) == 0) return applied;
        foreach (BattleEffectRoot effect in _hitOwners)
            for (int i = 0; i < pendingCount; i++) effect.Hits.Add(pending[i]);
        for (int i = 0; castHits != null && i < pendingCount; i++) castHits.Add(pending[i]);
        return applied;
    }
}
