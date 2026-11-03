using System;
using System.Collections.Generic;
using System.Diagnostics.CodeAnalysis;
using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: The newest pair of points a weapon trail's ribbon was stretched between, in FFX render space, and its colour
// bytes (R, G, B, A; 0x80 is 1.0).
internal readonly record struct BattleEffectTrail(Vector3 Start, Vector3 End, uint Colour);

// Bot: One live battle effect on one character it is drawn on. Instance numbers it for UE5; Anchor is that character;
// Copy counts the characters FFX has drawn the effect on, in the order it first did (op 0x5D copies an effect onto
// each target), CopyCount how many so far; Owner its attacker and targets; Hits every hit FFX applied while it ran,
// oldest first; Trail is set once it has stretched a ribbon.
internal readonly record struct BattleEffect(int Instance, BattleEffectKey Key, BattleParticipant Anchor, int Copy, int CopyCount,
                                             BattleEffectOwner Owner, IReadOnlyList<BattleEffectHit> Hits, BattleEffectTrail? Trail);

// Bot: Follows the effects FFX plays in battle from its battle common effect file (status and element auras, enemy
// death, reflect) and from each model's own effect data (attack hits, monster glows), which the yonishi ET engine
// runs as units of world 0's pool, 0x100 bytes each. A root unit is created per effect, labelled here by its file
// and effNo; it spawns child units, which do the drawing. Each unit is placed relative to the chr at its +0x18
// (FUN_008062c0); a root's is whoever started the effect (the attacker, for the enemy it killed), so the effect's
// characters are taken from the units that create its VFX objects: one copy per character drawn on. Game thread only.
internal sealed unsafe class BattleEffectTracker
{
    // Bot: FUN_007fd7f0(file, group, effNo, ownerKey) creates every world-0 root and leaves its pointer in
    // DAT_012a12f8. Unit +0 is non-zero while allocated, +0x18 the anchor chr, +0x1A its id (effNo << 8 plus a
    // serial), +0x1C the parent's pool index (0 on a root).
    private const nint SpawnRootRva        = 0x3FD7F0;
    private const nint LastRootPtrRva      = 0xEA12F8;
    private const nint BattleCommonFileRva = 0xD2A95C;
    private const nint SystemEffectFileRva = 0xD9FE98;
    private const nint WorldPtrsRva        = 0xEA40C0;
    private const int  WorldPoolOffset     = 0x20;
    private const int  UnitStride          = 0x100;
    private const int  UnitAnchorChr       = 0x18;
    private const int  UnitId              = 0x1A;
    private const int  UnitParent          = 0x1C;
    private const int  MaxDepth            = 16;

    // Bot: FUN_00813480(ribbon, start, end) adds a ribbon's newest pair of points. Its one caller is the update of
    // ET op 0x85 (FUN_008139b0), which reads the points from the unit's chr's weapon actor (FUN_00795b40): the weapon
    // effect's arguments 0x800E and 0x8001 are its model points 14 and 1, in world space by then. Op 0x40 keeps the
    // unit's colour at +0xC8.
    private const nint AddRibbonSampleRva  = 0x413480;
    private const int  UnitColour          = 0xC8;

    // Bot: FUN_0078f060(attacker, command serial, target, out, flags) applies the target's next hit of that command
    // and returns bit 1 when it did. A target's hit records: 2 blocks of 0x2D8 at chr+0x774, each +0 the next hit,
    // +1 the hit count, +2 the attacker, +3 the command serial, hits of 0x2C from +0x18.
    private const nint ApplyHitRva         = 0x38F060;
    private const uint HitApplied          = 2;
    private const int  ChrHitRecords       = 0x774;
    private const int  HitRecordStride     = 0x2D8;
    private const int  HitRecordBlocks     = 2;
    private const int  RecordNextHit       = 0;
    private const int  RecordHitCount      = 1;
    private const int  RecordAttacker      = 2;
    private const int  RecordCommand       = 3;
    private const int  RecordHits          = 0x18;
    private const int  HitStride           = 0x2C;
    private const int  HitReaction         = 0x00;
    private const int  HitOutcome          = 0x01;
    private const int  HitDamageMask       = 0x18;
    private const int  HitHp               = 0x20;
    private const int  HitMp               = 0x24;
    private const int  HitCtb              = 0x28;

    // Bot: A battle character's own effect data; party members' are found only here, and are their weapon file's.
    private const int  ChrEffectData          = 0x4C;
    private const int  PartyModelKind         = 0;

    // Bot: FUN_007fc9b0 starts a weapon trail with owner key ((serial + 0x300000) << 8) + chr.
    private const uint TrailOwnerKeyTop       = 0x30;

    // Bot: Loaded models' blocks (FUN_00825760, "SG:Ch_BlkAllocate"), 40 of 300 bytes: +0 the model id (-1 free),
    // +0x124 the model's own effect data, copied there under "[name]EffectData"; that copy is the file its effects
    // spawn from.
    private const nint ModelBlocksRva         = 0x1FC8D00;
    private const int  ModelBlockStride       = 300;
    private const int  ModelBlockCount        = 40;
    private const int  ModelBlockEffectData   = 0x124;

    // Bot: Both per-unit passes keep the unit they run at ctx+0x220 and its pool index at ctx+0x214.
    // FUN_0080cc00 publishes its context in DAT_012a12fc, with a copy of the world header at ctx+0x300;
    // FUN_0080bd50(world) takes its context from the top of the scratch stack, DAT_0119fe10[DAT_02332ea1].
    private const nint MainPassContextPtrRva = 0xEA12FC;
    private const int  MainPassPoolOffset    = 0x320;
    private const nint UnitPassRva           = 0x40BD50;
    private const nint ScratchTopsRva        = 0xD9FE10;
    private const nint ScratchDepthRva       = 0x1F32EA1;
    private const int  ContextUnit           = 0x220;
    private const int  ContextIndex          = 0x214;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_SpawnRoot(nint file, int group, int effNo, int ownerKey);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_UnitPass(ushort world);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_AddRibbonSample(nint ribbon, nint start, nint end);
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate uint d_ApplyHit(uint attacker, uint command, uint target, nint result, uint flags);

    private static FhCallHandle<d_SpawnRoot> SpawnRoot => new(new FhCallLocation("FFX.exe", SpawnRootRva));
    private static FhCallHandle<d_UnitPass>  UnitPass  => new(new FhCallLocation("FFX.exe", UnitPassRva));
    private static FhCallHandle<d_AddRibbonSample> AddRibbonSample => new(new FhCallLocation("FFX.exe", AddRibbonSampleRva));
    private static FhCallHandle<d_ApplyHit> ApplyHit => new(new FhCallLocation("FFX.exe", ApplyHitRva));

    // Bot: Resolved on first use: an FhCallHandle resolves its address and takes Fahrenheit's call-table lock each
    // time one is made, which costs more than these per-frame calls. A hook's next link is fixed once installed.
    private d_SpawnRoot? _nextSpawnRoot;
    private d_UnitPass? _nextUnitPass;
    private d_AddRibbonSample? _nextAddRibbonSample;
    private d_ApplyHit? _nextApplyHit;

    private readonly record struct DrawnCopy(byte Chr, int Instance);

    private sealed class Root(BattleEffectKey key, ushort id, int spawnedUpdate)
    {
        public BattleEffectKey Key      { get; } = key;
        public ushort          Id       { get; } = id;
        public int             SpawnedUpdate { get; } = spawnedUpdate;
        public List<DrawnCopy> Copies   { get; } = new();
        public BattleEffectTrail? Trail { get; set; }
        public List<BattleEffectHit> Hits { get; } = new();
    }

    private readonly FhLogger _logger;
    private readonly Dictionary<nint, Root> _roots = new();
    private readonly List<nint> _ended = new();
    private readonly List<Root> _hitOwners = new();
    private readonly Dictionary<byte, BattleCharacter> _characters = new();
    private readonly HashSet<nint> _reportedFiles = new();
    private readonly HashSet<int> _reportedWeaponless = new();
    private int _nextInstance;
    private int _update;

    private nint _unitPassContext;
    private int  _unitPassWorld;

    public BattleEffectTracker(FhLogger logger)
    {
        _logger = logger;
    }

    public void Install(FhModule owner)
    {
        if (!SpawnRoot.hook(owner, h_spawn_root) || !UnitPass.hook(owner, h_unit_pass) || !AddRibbonSample.hook(owner, h_add_ribbon_sample)
            || !ApplyHit.hook(owner, h_apply_hit))
            _logger.Error("[battle-effects] ET hooks failed; battle effects cannot be replaced.");
    }

    // Bot: The characters the live effects read by the last ReadLive involve (anchors, attackers, targets), by chr.
    public IReadOnlyDictionary<byte, BattleCharacter> Characters => _characters;

    // Bot: Drops ended effects and lists the live ones that have drawn, with the characters they involve.
    // Outside battle the pool is not FFX's to keep, so nothing is read there.
    public void ReadLive(List<BattleEffect> live)
    {
        live.Clear();
        _characters.Clear();
        _update++;
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0)
        {
            _roots.Clear();
            _reportedFiles.Clear();
            return;
        }

        _ended.Clear();
        foreach ((nint root, Root effect) in _roots)
        {
            if (!IsLive(root, effect))
            {
                _ended.Add(root);
                continue;
            }
            if (effect.Copies.Count == 0) continue;

            BattleEffectOwner owner = BattleEffectOwnerReader.Read(root);
            if (owner.Attacker is byte attacker) Involve(attacker);
            foreach (byte target in owner.Targets) Involve(target);
            foreach (BattleEffectHit hit in effect.Hits) Involve(hit.Target);
            for (int copy = 0; copy < effect.Copies.Count; copy++)
            {
                DrawnCopy drawn = effect.Copies[copy];
                live.Add(new BattleEffect(drawn.Instance, effect.Key, Involve(drawn.Chr).Participant, copy, effect.Copies.Count, owner, effect.Hits, effect.Trail));
            }
        }
        foreach (nint root in _ended) _roots.Remove(root);
    }

    private BattleCharacter Involve(byte chr)
    {
        if (!_characters.TryGetValue(chr, out BattleCharacter character)) _characters[chr] = character = BattleCharacterReader.Read(chr);
        return character;
    }

    // Bot: While a VFX object is created or updated: the battle effect whose unit is running, if any.
    public bool TryGetRunningEffect(out BattleEffectKey key)
    {
        key = default;
        if (!TryGetRunningRoot(out byte* unit, out Root? effect)) return false;

        key = effect.Key;
        DrawOn(effect, unit[UnitAnchorChr]);
        return true;
    }

    private void DrawOn(Root effect, byte chr)
    {
        foreach (DrawnCopy copy in effect.Copies)
            if (copy.Chr == chr) return;
        effect.Copies.Add(new DrawnCopy(chr, ++_nextInstance));
    }

    private bool TryGetRunningRoot(out byte* unit, [NotNullWhen(true)] out Root? effect)
    {
        effect = null;
        unit = null;
        if (_roots.Count == 0 || !TryGetRunningUnit(out unit, out nint pool)) return false;

        byte* root = unit;
        for (int depth = 0; depth < MaxDepth; depth++)
        {
            ushort parent = *(ushort*)(root + UnitParent);
            if (parent == 0) break;
            root = (byte*)(pool + parent * UnitStride);
        }

        return _roots.TryGetValue((nint)root, out effect);
    }

    private bool TryGetRunningUnit(out byte* unit, out nint pool)
    {
        unit = null;
        pool = 0;

        nint context = FhUtil.get_at<nint>(MainPassContextPtrRva);
        if (context != 0)
        {
            pool = *(nint*)(context + MainPassPoolOffset);
        }
        else if (_unitPassContext != 0)
        {
            context = _unitPassContext;
            nint world = FhUtil.get_at<nint>(WorldPtrsRva + _unitPassWorld * 4);
            pool = world == 0 ? 0 : *(nint*)(world + WorldPoolOffset);
        }
        else
        {
            return false;
        }

        unit = *(byte**)(context + ContextUnit);
        short index = *(short*)(context + ContextIndex);
        return unit != null && pool != 0 && index >= 0 && (nint)unit == pool + index * UnitStride;
    }

    private static bool IsLive(nint root, Root effect)
        => *(nint*)root != 0 && *(ushort*)(root + UnitParent) == 0 && *(ushort*)(root + UnitId) == effect.Id;

    // Bot: A spawn fails only when all 16 of the world's file slots hold other files, and then leaves DAT_012a12f8
    // at the previous root, which this would relabel. Assumed not to happen with the few files a battle loads.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_spawn_root(nint file, int group, int effNo, int ownerKey)
    {
        (_nextSpawnRoot ??= SpawnRoot.chain_from(h_spawn_root).fnptr!)(file, group, effNo, ownerKey);
        nint root = FhUtil.get_at<nint>(LastRootPtrRva);
        if (root == 0) return;

        if (TryKeyOf(file, (short)effNo, ownerKey, out BattleEffectKey key))
            _roots[root] = new Root(key, *(ushort*)(root + UnitId), _update);
        else
            _roots.Remove(root);
    }

    private bool TryKeyOf(nint file, int effNo, int ownerKey, out BattleEffectKey key)
    {
        key = new BattleEffectKey(BattleEffectKey.BattleCommon, BattleEffectRole.Number, effNo);
        if (file == 0 || Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0) return false;
        if (file == FhUtil.get_at<nint>(BattleCommonFileRva)) return true;
        if (file == FhUtil.get_at<nint>(SystemEffectFileRva)) return false;

        BattleEffectRole role = (uint)ownerKey >> 24 == TrailOwnerKeyTop ? BattleEffectRole.Trail : BattleEffectRole.Number;

        Chr* characters = Globals.Battle.player_characters;
        for (int chr = 0; characters != null && chr < BattleParticipantReader.ChrCount; chr++)
        {
            Chr* character = characters + chr;
            if (*(nint*)((byte*)character + ChrEffectData) != file) continue;

            if (role == BattleEffectRole.Number && effNo == character->stat_effect_hit_num) role = BattleEffectRole.Hit;
            key = new BattleEffectKey(ModelOwningEffectsOf(chr, character), role, effNo);
            return true;
        }

        for (int block = 0; block < ModelBlockCount; block++)
        {
            byte* entry = FhUtil.ptr_at<byte>(ModelBlocksRva + block * ModelBlockStride);
            int modelId = *(int*)entry;
            if (modelId == -1 || *(nint*)(entry + ModelBlockEffectData) != file) continue;

            key = new BattleEffectKey((ushort)modelId, role, effNo);
            return true;
        }

        if (_reportedFiles.Add(file))
            _logger.Error($"[battle-effects] effects spawn from file {file:X8}, which is neither battle common nor a loaded model's; they cannot be replaced.");
        return false;
    }

    // Bot: A party member's effect data is their weapon file's, so their effects are their equipped weapon's
    // (save equipment's model id, kind 4: chr/wep/wNNN). Anyone else's are their own model's.
    private ushort ModelOwningEffectsOf(int chr, Chr* character)
    {
        ushort model = (ushort)character->model_id;
        if (model >> 12 != PartyModelKind) return model;

        ushort weapon = BattleCharacterReader.WeaponOf(character);
        if (weapon != BattleCharacter.NoWeapon) return weapon;

        if (_reportedWeaponless.Add(chr))
            _logger.Error($"[battle-effects] chr {chr} (model 0x{model:X4}) has equipment {character->ram.wpn_inv_idx} with model 0x{weapon:X4}, not a weapon; its effects are keyed by its own model instead.");
        return model;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_add_ribbon_sample(nint ribbon, nint start, nint end)
    {
        if (TryGetRunningRoot(out byte* unit, out Root? effect))
            effect.Trail = new BattleEffectTrail(ToRenderSpace((Vector4*)start), ToRenderSpace((Vector4*)end), *(uint*)(unit + UnitColour));
        return (_nextAddRibbonSample ??= AddRibbonSample.chain_from(h_add_ribbon_sample).fnptr!)(ribbon, start, end);
    }

    private static Vector3 ToRenderSpace(Vector4* world) => new(-world->X, -world->Y, world->Z);

    // Bot: The effects a hit FFX applies belongs to. From inside an effect (ET op 0x22, skills and spells): the one
    // running. Otherwise, as for a normal attack, whose hit FUN_007b7680 applies right after starting the hit
    // effect: every followed effect started this update whose owner is that attacker and whose targets include that
    // character. An older effect may keep its owner slot (a status aura) and would collect later attacks' hits.
    private void CollectHitOwners(uint attacker, uint target, List<Root> owners)
    {
        owners.Clear();
        if (TryGetRunningRoot(out _, out Root? running))
        {
            owners.Add(running);
            return;
        }
        foreach ((nint root, Root effect) in _roots)
        {
            if (effect.SpawnedUpdate != _update || !IsLive(root, effect)) continue;
            BattleEffectOwner owner = BattleEffectOwnerReader.Read(root);
            if (owner.Attacker == attacker && Array.IndexOf(owner.Targets, (byte)target) >= 0) owners.Add(effect);
        }
    }

    // Bot: Keeps each hit FFX applies for the followed effects it belongs to. The hit it will apply is read before
    // the call: once a record's last hit is applied, FFX may clear the record.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private uint h_apply_hit(uint attacker, uint command, uint target, nint result, uint flags)
    {
        Chr* characters = Globals.Battle.player_characters;
        if (characters == null || target >= BattleParticipantReader.ChrCount || _roots.Count == 0)
            return (_nextApplyHit ??= ApplyHit.chain_from(h_apply_hit).fnptr!)(attacker, command, target, result, flags);

        CollectHitOwners(attacker, target, _hitOwners);
        if (_hitOwners.Count == 0) return (_nextApplyHit ??= ApplyHit.chain_from(h_apply_hit).fnptr!)(attacker, command, target, result, flags);

        byte* records = (byte*)(characters + target) + ChrHitRecords;
        Span<BattleEffectHit> pending = stackalloc BattleEffectHit[HitRecordBlocks];
        int pendingCount = 0;
        for (int block = 0; block < HitRecordBlocks; block++)
        {
            byte* record = records + block * HitRecordStride;
            if (record[RecordAttacker] != (byte)attacker || record[RecordCommand] != (byte)command || record[RecordNextHit] >= record[RecordHitCount]) continue;

            byte* hit = record + RecordHits + record[RecordNextHit] * HitStride;
            pending[pendingCount++] = new BattleEffectHit((byte)target, (sbyte)hit[HitReaction], (sbyte)hit[HitOutcome], *(ushort*)(hit + HitDamageMask),
                                                          *(int*)(hit + HitHp), *(int*)(hit + HitMp), *(int*)(hit + HitCtb));
        }

        uint applied = (_nextApplyHit ??= ApplyHit.chain_from(h_apply_hit).fnptr!)(attacker, command, target, result, flags);
        if ((applied & HitApplied) == 0) return applied;
        foreach (Root effect in _hitOwners)
            for (int i = 0; i < pendingCount; i++) effect.Hits.Add(pending[i]);
        return applied;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_unit_pass(ushort world)
    {
        byte depth = FhUtil.get_at<byte>(ScratchDepthRva);
        _unitPassContext = FhUtil.get_at<nint>(ScratchTopsRva + depth * 4);
        _unitPassWorld = world;
        (_nextUnitPass ??= UnitPass.chain_from(h_unit_pass).fnptr!)(world);
        _unitPassContext = 0;
    }
}
