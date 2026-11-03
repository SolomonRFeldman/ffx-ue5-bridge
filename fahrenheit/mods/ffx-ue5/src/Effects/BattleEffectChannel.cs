using System.Collections.Generic;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every live battle effect once per game update, read by the plugin's FFXBattleEffectChannel.
// Sequence-locked: the sequence is odd while a write is in progress. Header: sequence u32, layout version u32,
// effect count u32. Per effect (EffectStride bytes from OffEffects): instance i32, effNo i32, source u16 (a model
// id, or 0xFFFF for battle common), has-trail u8, role u8 (BattleEffectRole), trail colour u32 at +12, trail start
// and end (f32 xyz) at +16, its anchor as a BattleParticipantLayout participant at +40, then its owner: attacker
// chr u8 (0xFF for none), target count u8, 8 target chrs, its copy u8 and copy count u8 (BattleEffect.Copy), and the
// hits FFX applied while it ran: the count u32 and
// the newest MaxHits, hit n at slot n % MaxHits (HitStride each: target chr u8, reaction i8, outcome i8, pad,
// damage mask u16, pad, hp i32, mp i32, ctb i32). After the effects, one entry per battle character (CharacterStride
// from OffCharacters, by chr): involved u8 (1 when a live effect involves it this update), pad, weapon look u16
// (0xFFFF for none), weapon elements u8, flying u8, ground i8 (-1 for none), pad, its participant at +8, then its
// body (BattleCharacterBody): height, width, size scale and hover height, f32 each.
internal sealed class BattleEffectChannel
{
    public const string MmfName = "FFX_UE5_BattleEffects";
    public const int    MmfSize = OffCharacters + BattleParticipantReader.ChrCount * CharacterStride;

    private const uint LayoutVersion = 6;
    private const int  OffSequence   = 0;
    private const int  OffLayout     = 4;
    private const int  OffCount      = 8;
    private const int  OffEffects    = 16;
    private const int  MaxEffects    = 64;
    private const int  OffHasTrail   = 10;
    private const int  OffRole       = 11;
    private const int  OffColour     = 12;
    private const int  OffStart      = 16;
    private const int  OffEnd        = 28;
    private const int  OffAnchor     = 40;
    private const int  OffAttacker   = OffAnchor + BattleParticipantLayout.Stride;
    private const int  OffTargetCount = OffAttacker + 1;
    private const int  OffTargets    = OffAttacker + 2;
    private const int  MaxTargets    = 8;
    private const int  OffCopy       = OffAttacker + 10;
    private const int  OffCopyCount  = OffAttacker + 11;
    private const int  OffHitCount   = OffAttacker + 12;
    private const int  OffHits       = OffAttacker + 16;
    private const int  MaxHits       = 8;
    private const int  HitStride     = 20;
    private const int  EffectStride  = OffHits + MaxHits * HitStride;
    private const byte NoAttacker    = 0xFF;

    private const int  OffCharacters      = OffEffects + MaxEffects * EffectStride;
    private const int  CharacterInvolved  = 0;
    private const int  CharacterWeapon    = 2;
    private const int  CharacterElements  = 4;
    private const int  CharacterFlying    = 5;
    private const int  CharacterGround    = 6;
    private const int  CharacterParticipant = 8;
    private const int  CharacterBody      = CharacterParticipant + BattleParticipantLayout.Stride;
    private const int  CharacterStride    = CharacterBody + 16;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger _logger;

    private uint _sequence;
    private bool _publishedEmpty;
    private bool _reportedOverflow;

    public BattleEffectChannel(FhLogger logger)
    {
        _logger = logger;
    }

    public void Open()
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, _logger);
        _channel.WriteUInt32(OffLayout, LayoutVersion);
    }

    // Bot: Game thread. With no battle effect live, one empty publish and then no work per frame.
    public void Publish(IReadOnlyList<BattleEffect> effects, IReadOnlyDictionary<byte, BattleCharacter> characters)
    {
        if (!_channel.IsOpen) return;
        if (effects.Count == 0)
        {
            if (_publishedEmpty) return;
            _publishedEmpty = true;
        }
        else
        {
            _publishedEmpty = false;
        }

        if (effects.Count > MaxEffects && !_reportedOverflow)
        {
            _reportedOverflow = true;
            _logger.Error($"[battle-effects] {effects.Count} battle effects are live, more than {MaxEffects}; UE5 does not see the rest.");
        }

        _channel.WriteUInt32(OffSequence, ++_sequence);

        int count = System.Math.Min(effects.Count, MaxEffects);
        for (int i = 0; i < count; i++) WriteEffect(OffEffects + i * EffectStride, effects[i]);
        for (int chr = 0; chr < BattleParticipantReader.ChrCount; chr++)
            WriteCharacter(OffCharacters + chr * CharacterStride, characters.TryGetValue((byte)chr, out BattleCharacter character) ? character : null);

        _channel.WriteUInt32(OffCount, (uint)count);
        _channel.WriteUInt32(OffSequence, ++_sequence);
    }

    private void WriteEffect(int at, BattleEffect effect)
    {
        int instance = effect.Instance;
        int effNo    = effect.Key.EffNo;
        _channel.WriteStruct(at + 0, ref instance);
        _channel.WriteStruct(at + 4, ref effNo);
        _channel.WriteUInt16(at + 8, effect.Key.Source);
        _channel.WriteByte(at + OffHasTrail, effect.Trail.HasValue ? (byte)1 : (byte)0);
        _channel.WriteByte(at + OffRole, (byte)effect.Key.Role);
        if (effect.Trail is BattleEffectTrail trail)
        {
            uint colour = trail.Colour;
            System.Numerics.Vector3 start = trail.Start, end = trail.End;
            _channel.WriteStruct(at + OffColour, ref colour);
            _channel.WriteStruct(at + OffStart, ref start);
            _channel.WriteStruct(at + OffEnd, ref end);
        }
        BattleParticipantLayout.Write(_channel, at + OffAnchor, effect.Anchor);
        _channel.WriteByte(at + OffCopy, (byte)effect.Copy);
        _channel.WriteByte(at + OffCopyCount, (byte)effect.CopyCount);
        WriteOwner(at, effect.Owner);
        WriteHits(at, effect.Hits);
    }

    private void WriteOwner(int at, BattleEffectOwner owner)
    {
        int targets = System.Math.Min(owner.Targets.Length, MaxTargets);
        _channel.WriteByte(at + OffAttacker, owner.Attacker ?? NoAttacker);
        _channel.WriteByte(at + OffTargetCount, (byte)targets);
        for (int i = 0; i < targets; i++) _channel.WriteByte(at + OffTargets + i, owner.Targets[i]);
    }

    private void WriteHits(int at, IReadOnlyList<BattleEffectHit> hits)
    {
        _channel.WriteUInt32(at + OffHitCount, (uint)hits.Count);
        for (int n = System.Math.Max(0, hits.Count - MaxHits); n < hits.Count; n++)
        {
            BattleEffectHit hit = hits[n];
            int slot = at + OffHits + n % MaxHits * HitStride;
            int hp = hit.Hp, mp = hit.Mp, ctb = hit.Ctb;
            _channel.WriteByte(slot + 0, hit.Target);
            _channel.WriteByte(slot + 1, (byte)hit.Reaction);
            _channel.WriteByte(slot + 2, (byte)hit.Outcome);
            _channel.WriteUInt16(slot + 4, hit.DamageMask);
            _channel.WriteStruct(slot + 8, ref hp);
            _channel.WriteStruct(slot + 12, ref mp);
            _channel.WriteStruct(slot + 16, ref ctb);
        }
    }

    private void WriteCharacter(int at, BattleCharacter? character)
    {
        _channel.WriteByte(at + CharacterInvolved, character.HasValue ? (byte)1 : (byte)0);
        if (character is not BattleCharacter involved) return;

        _channel.WriteUInt16(at + CharacterWeapon, involved.WeaponModel);
        _channel.WriteByte(at + CharacterElements, (byte)involved.WeaponElements);
        _channel.WriteByte(at + CharacterFlying, involved.Body.Flying ? (byte)1 : (byte)0);
        _channel.WriteByte(at + CharacterGround, (byte)involved.Body.Ground);
        BattleParticipantLayout.Write(_channel, at + CharacterParticipant, involved.Participant);

        float height = involved.Body.Height, width = involved.Body.Width, scale = involved.Body.SizeScale, hover = involved.Body.HoverHeight;
        _channel.WriteStruct(at + CharacterBody + 0, ref height);
        _channel.WriteStruct(at + CharacterBody + 4, ref width);
        _channel.WriteStruct(at + CharacterBody + 8, ref scale);
        _channel.WriteStruct(at + CharacterBody + 12, ref hover);
    }
}
