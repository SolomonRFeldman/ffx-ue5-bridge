using System.Collections.Generic;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every live battle effect once per game update, read by the plugin's FFXBattleEffectChannel while FFX
// waits at the frame gate. Header: layout version u32, effect count u32. Per effect (EffectStride bytes from
// OffEffects): instance i32, effNo i32, source u16 (a model id, or 0xFFFF for battle common), has-trail u8, role u8
// (BattleEffectRole), trail colour u32 at +12, trail start and end (f32 xyz) at +16, the chr it is drawn on u8 at +40, then
// its owner: attacker chr u8 (0xFF for none), target count u8, 8 target chrs, its copy u8 and copy count u8
// (BattleEffect.Copy), and at +56 the hits FFX applied while it ran (EffectHitLayout). After the effects, every
// battle character by chr (BattleCharacterLayout), which places the chr it is drawn on.
internal sealed class BattleEffectChannel
{
    public const string MmfName = "FFX_UE5_BattleEffects";
    public const int    MmfSize = OffCharacters + BattleParticipantReader.ChrCount * BattleCharacterLayout.Stride;

    private const uint LayoutVersion = 9;
    private const int  OffLayout     = 0;
    private const int  OffCount      = 4;
    private const int  OffEffects    = 16;
    private const int  MaxEffects    = 64;
    private const int  OffHasTrail   = 10;
    private const int  OffRole       = 11;
    private const int  OffColour     = 12;
    private const int  OffStart      = 16;
    private const int  OffEnd        = 28;
    private const int  OffDrawnOn    = 40;
    private const int  OffAttacker   = 41;
    private const int  OffTargetCount = 42;
    private const int  OffTargets    = 43;
    private const int  MaxTargets    = 8;
    private const int  OffCopy       = 51;
    private const int  OffCopyCount  = 52;
    private const int  OffHits       = 56;
    private const int  EffectStride  = OffHits + EffectHitLayout.Size;
    private const byte NoAttacker    = 0xFF;

    private const int  OffCharacters = OffEffects + MaxEffects * EffectStride;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger _logger;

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

        int count = System.Math.Min(effects.Count, MaxEffects);
        for (int i = 0; i < count; i++) WriteEffect(OffEffects + i * EffectStride, effects[i]);
        BattleCharacterLayout.WriteAll(_channel, OffCharacters, characters);

        _channel.WriteUInt32(OffCount, (uint)count);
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
        _channel.WriteByte(at + OffDrawnOn, effect.DrawnOn);
        _channel.WriteByte(at + OffCopy, (byte)effect.Copy);
        _channel.WriteByte(at + OffCopyCount, (byte)effect.CopyCount);
        WriteOwner(at, effect.Owner);
        EffectHitLayout.Write(_channel, at + OffHits, effect.Hits);
    }

    private void WriteOwner(int at, BattleEffectOwner owner)
    {
        int targets = System.Math.Min(owner.Targets.Length, MaxTargets);
        _channel.WriteByte(at + OffAttacker, owner.Attacker ?? NoAttacker);
        _channel.WriteByte(at + OffTargetCount, (byte)targets);
        for (int i = 0; i < targets; i++) _channel.WriteByte(at + OffTargets + i, owner.Targets[i]);
    }
}
