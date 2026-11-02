using System.Collections.Generic;
using System.IO.MemoryMappedFiles;
using System.Numerics;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every spell playing once per game update, read by the plugin's FFXSpellCastChannel.
// Sequence-locked: the sequence is odd while a write is in progress. Header: sequence u32, layout version u32,
// cast count u32. Per cast (CastStride bytes from OffCasts): phase u8, target count u8, pad u16, magic id i32,
// counter i32, pad u32, then the caster and MaxTargets targets as participants of ParticipantStride bytes:
// chr u8, has-actor u8, actor slot u16, pad, the render matrix at +16 (16 x f32, row-vector), the model points
// at +80 (PointCount x f32 xyz), all FFX render space.
internal sealed class SpellCastChannel
{
    public const string MmfName = "FFX_UE5_Spells";
    public const int    MmfSize = OffCasts + MaxCasts * CastStride;

    private const uint LayoutVersion     = 2;
    private const int  OffSequence       = 0;
    private const int  OffLayout         = 4;
    private const int  OffCount          = 8;
    private const int  OffCasts          = 16;
    private const int  MaxCasts          = 4;
    private const int  MaxTargets        = 8;
    private const int  OffCaster         = 16;
    private const int  ParticipantStride = 352;
    private const int  ParticipantMatrix = 16;
    private const int  ParticipantPoints = 80;
    private const int  CastStride        = OffCaster + (1 + MaxTargets) * ParticipantStride;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger _logger;

    private uint _sequence;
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
    public void Publish(IReadOnlyList<SpellCast> casts)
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

        _channel.WriteUInt32(OffSequence, ++_sequence);

        int count = 0;
        foreach (SpellCast cast in casts)
        {
            if (count == MaxCasts) break;
            WriteCast(OffCasts + count * CastStride, cast);
            count++;
        }

        _channel.WriteUInt32(OffCount, (uint)count);
        _channel.WriteUInt32(OffSequence, ++_sequence);
    }

    private void WriteCast(int at, SpellCast cast)
    {
        int targetCount = System.Math.Min(cast.Targets.Count, MaxTargets);
        int magicId = cast.MagicId;
        int counter = cast.Counter;

        _channel.WriteByte  (at + 0, (byte)cast.Phase);
        _channel.WriteByte  (at + 1, (byte)targetCount);
        _channel.WriteStruct(at + 4, ref magicId);
        _channel.WriteStruct(at + 8, ref counter);

        WriteParticipant(at + OffCaster, cast.Caster);
        for (int i = 0; i < targetCount; i++) WriteParticipant(at + OffCaster + (1 + i) * ParticipantStride, cast.Targets[i]);
    }

    private void WriteParticipant(int at, SpellParticipant participant)
    {
        Matrix4x4 matrix = participant.RenderMatrix;
        _channel.WriteByte  (at + 0, participant.Chr);
        _channel.WriteByte  (at + 1, participant.HasActor ? (byte)1 : (byte)0);
        _channel.WriteUInt16(at + 2, participant.ActorSlot);
        _channel.WriteStruct(at + ParticipantMatrix, ref matrix);

        if (participant.Points == null) return;
        for (int point = 0; point < ModelPointReader.PointCount; point++)
        {
            Vector3 position = participant.Points[point];
            _channel.WriteStruct(at + ParticipantPoints + point * 12, ref position);
        }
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
