using System.Collections.Generic;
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
    // DAT_012a12f8.
    private const nint SpawnRootRva        = 0x3FD7F0;
    private const nint LastRootPtrRva      = 0xEA12F8;
    private const nint BattleCommonFileRva = 0xD2A95C;
    private const nint SystemEffectFileRva = 0xD9FE98;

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

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_SpawnRoot(nint file, int group, int effNo, int ownerKey);

    private readonly CachedCall<d_SpawnRoot> _spawnRoot = CachedCall<d_SpawnRoot>.InFfx(SpawnRootRva);

    private readonly FhLogger _logger;
    private readonly EtRunningUnit _runningUnit;
    private readonly BattleEffectRoots _roots;
    private readonly BattleEffectTrailSampler _trails;
    private readonly BattleEffectHitAttribution _hits;
    private readonly List<nint> _ended = new();
    private readonly Dictionary<byte, BattleCharacter> _characters = new();
    private readonly HashSet<nint> _reportedFiles = new();
    private readonly HashSet<int> _reportedWeaponless = new();
    private int _nextInstance;

    public BattleEffectTracker(FhLogger logger)
    {
        _logger      = logger;
        _runningUnit = new EtRunningUnit();
        _roots       = new BattleEffectRoots(_runningUnit);
        _trails      = new BattleEffectTrailSampler(_roots);
        _hits        = new BattleEffectHitAttribution(_roots);
    }

    public void Install(FhModule owner)
    {
        if (!_spawnRoot.Hook(owner, h_spawn_root) || !_runningUnit.Install(owner) || !_trails.Install(owner) || !_hits.Install(owner))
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
        _roots.BeginUpdate();
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0)
        {
            _roots.Clear();
            _reportedFiles.Clear();
            return;
        }

        _ended.Clear();
        foreach ((nint root, BattleEffectRoot effect) in _roots)
        {
            if (!BattleEffectRoots.IsLive(root, effect))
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
                BattleEffectRoot.DrawnCopy drawn = effect.Copies[copy];
                live.Add(new BattleEffect(drawn.Instance, effect.Key, Involve(drawn.Chr).Participant, copy, effect.Copies.Count, owner, effect.Hits, effect.Trail));
            }
        }
        foreach (nint root in _ended) _roots.Unfollow(root);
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
        if (!_roots.TryGetRunning(out byte* unit, out BattleEffectRoot? effect)) return false;

        key = effect.Key;
        DrawOn(effect, unit[EtUnit.AnchorChr]);
        return true;
    }

    private void DrawOn(BattleEffectRoot effect, byte chr)
    {
        foreach (BattleEffectRoot.DrawnCopy copy in effect.Copies)
            if (copy.Chr == chr) return;
        effect.Copies.Add(new BattleEffectRoot.DrawnCopy(chr, ++_nextInstance));
    }

    // Bot: A spawn fails only when all 16 of the world's file slots hold other files, and then leaves DAT_012a12f8
    // at the previous root, which this would relabel. Assumed not to happen with the few files a battle loads.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_spawn_root(nint file, int group, int effNo, int ownerKey)
    {
        _spawnRoot.Next(file, group, effNo, ownerKey);
        nint root = FhUtil.get_at<nint>(LastRootPtrRva);
        if (root == 0) return;

        if (TryKeyOf(file, (short)effNo, ownerKey, out BattleEffectKey key))
            _roots.Follow(root, new BattleEffectRoot(key, *(ushort*)(root + EtUnit.Id), _roots.Update));
        else
            _roots.Unfollow(root);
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
}
