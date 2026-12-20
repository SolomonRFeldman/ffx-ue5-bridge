using System.Collections.Generic;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every spell playing once per game update, read by the plugin's FFXSpellCastChannel while FFX waits at
// the frame gate. Header: layout version u32, cast count u32. Per cast (CastStride bytes from OffCasts): phase u8,
// target count u8, caster chr u8, pad, magic id i32, counter i32, MaxTargets target chrs, then the hits FFX applied
// for it (EffectHitLayout). After the casts, every battle character by chr (BattleCharacterLayout).
internal sealed class SpellCastChannel
{
    public const string MmfName = "FFX_UE5_Spells";
    public const int    MmfSize = OffCharacters + BattleParticipantReader.ChrCount * BattleCharacterLayout.Stride;

    private const uint LayoutVersion  = 6;
    private const int  OffLayout      = 0;
    private const int  OffCount       = 4;
    private const int  OffCasts       = 16;
    private const int  MaxCasts       = 4;
    private const int  MaxTargets     = 8;
    private const int  OffPhase       = 0;
    private const int  OffTargetCount = 1;
    private const int  OffCaster      = 2;
    private const int  OffMagicId     = 4;
    private const int  OffCounter     = 8;
    private const int  OffTargets     = 12;
    private const int  OffHits        = OffTargets + MaxTargets;
    private const int  CastStride     = OffHits + EffectHitLayout.Size;
    private const int  OffCharacters  = OffCasts + MaxCasts * CastStride;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger _logger;

    private bool _publishedEmpty;
    private bool _reportedOverflow;

    public SpellCastChannel(FhLogger logger)
    {
        _logger = logger;
    }

    public void Open()
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, _logger);
        _channel.WriteUInt32(OffLayout, LayoutVersion);
    }

    // Bot: Game thread. With no spell playing, one empty publish and then no work per frame.
    public void Publish(IReadOnlyList<SpellCast> casts, IReadOnlyDictionary<byte, BattleCharacter> characters)
    {
        if (!_channel.IsOpen) return;
        if (casts.Count == 0)
        {
            if (_publishedEmpty) return;
            _publishedEmpty = true;
        }
        else
        {
            _publishedEmpty = false;
        }

        ReportOverflow(casts);

        int count = System.Math.Min(casts.Count, MaxCasts);
        for (int i = 0; i < count; i++) WriteCast(OffCasts + i * CastStride, casts[i]);
        BattleCharacterLayout.WriteAll(_channel, OffCharacters, characters);

        _channel.WriteUInt32(OffCount, (uint)count);
    }

    private void WriteCast(int at, SpellCast cast)
    {
        int targetCount = System.Math.Min(cast.Targets.Count, MaxTargets);
        int magicId = cast.MagicId;
        int counter = cast.Counter;

        _channel.WriteByte  (at + OffPhase, (byte)cast.Phase);
        _channel.WriteByte  (at + OffTargetCount, (byte)targetCount);
        _channel.WriteByte  (at + OffCaster, cast.Caster);
        _channel.WriteStruct(at + OffMagicId, ref magicId);
        _channel.WriteStruct(at + OffCounter, ref counter);
        for (int i = 0; i < targetCount; i++) _channel.WriteByte(at + OffTargets + i, cast.Targets[i]);
        EffectHitLayout.Write(_channel, at + OffHits, cast.Hits);
    }

    private void ReportOverflow(IReadOnlyList<SpellCast> casts)
    {
        if (_reportedOverflow) return;

        bool tooManyCasts = casts.Count > MaxCasts;
        bool tooManyTargets = false;
        foreach (SpellCast cast in casts) tooManyTargets |= cast.Targets.Count > MaxTargets;
        if (!tooManyCasts && !tooManyTargets) return;

        _reportedOverflow = true;
        _logger.Error($"[spells] more than {MaxCasts} casts, or a cast with more than {MaxTargets} targets, are playing; " +
                      "UE5 does not see the rest.");
    }
}
