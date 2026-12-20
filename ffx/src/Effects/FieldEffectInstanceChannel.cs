using System;
using System.IO.MemoryMappedFiles;
using System.Numerics;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes every fp entry of the loaded room once per game update, replaced or not, read by the plugin's
// FFXFieldEffectInstanceChannel while FFX waits at the frame gate. Header: layout version u32, instance count u32,
// level name length u16, then the level name (UTF-8) at OffLevelName. Per instance (InstanceStride bytes from
// OffInstances): entry index u16, run state u8, has-matrix u8, bound u8, pad, bone u16, FFX's row-vector world matrix
// (16 x f32, FFX world units, y down; meaningful only with has-matrix set), then with bound set the actor whose bone
// FFX binds the entry to, as a participant (chr 0xFF).
internal sealed class FieldEffectInstanceChannel
{
    public const string MmfName = "FFX_UE5_FieldEffects";
    public const int    MmfSize = OffInstances + MaxInstances * InstanceStride;

    private const uint LayoutVersion   = 4;
    private const int  OffLayout       = 0;
    private const int  OffCount        = 4;
    private const int  OffLevelLength  = 12;
    private const int  OffLevelName    = 16;
    private const int  MaxLevelName    = 48;
    private const int  OffInstances    = 64;
    private const int  InstanceBound   = 4;
    private const int  InstanceBone    = 6;
    private const int  InstanceMatrix  = 8;
    private const int  InstanceActor   = 72;
    private const int  InstanceStride  = InstanceActor + BattleParticipantLayout.Stride;
    private const int  MaxInstances    = FieldEffectPlacement.Capacity;

    private readonly SharedMemoryChannel _channel = new();
    private readonly FhLogger _logger;

    private bool _publishedEmpty;
    private bool _reportedStrayBinding;

    public FieldEffectInstanceChannel(FhLogger logger)
    {
        _logger = logger;
    }

    public void Open()
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, _logger);
        _channel.WriteUInt32(OffLayout, LayoutVersion);
    }

    // Bot: Game thread. A room with no entries is published once, then costs no work per frame.
    public void Publish(string level, int entryCount, FieldEffectPlacement placement)
    {
        if (!_channel.IsOpen) return;
        if (entryCount == 0)
        {
            if (_publishedEmpty) return;
            _publishedEmpty = true;
        }
        else
        {
            _publishedEmpty = false;
        }

        byte[] levelBytes = Encoding.UTF8.GetBytes(level);
        int levelLength = Math.Min(levelBytes.Length, MaxLevelName);
        _channel.WriteUInt16(OffLevelLength, (ushort)levelLength);
        if (levelLength > 0) _channel.WriteBytes(OffLevelName, levelBytes, levelLength);

        for (int entry = 0; entry < entryCount; entry++)
        {
            int at = OffInstances + entry * InstanceStride;
            bool hasMatrix = placement.TryGetMatrix(entry, out Matrix4x4 matrix);

            _channel.WriteUInt16(at + 0, (ushort)entry);
            _channel.WriteByte  (at + 2, (byte)FieldEffectPlacement.ReadRunState(entry));
            _channel.WriteByte  (at + 3, hasMatrix ? (byte)1 : (byte)0);
            if (hasMatrix) _channel.WriteStruct(at + InstanceMatrix, ref matrix);
            WriteBoundActor(at, entry);
        }

        _channel.WriteUInt32(OffCount, (uint)entryCount);
    }

    private unsafe void WriteBoundActor(int at, int entry)
    {
        bool bound = FieldEffectPlacement.TryReadBoundActor(entry, out nint actor, out int bone) && IsInActorArray(actor, entry);
        _channel.WriteByte(at + InstanceBound, bound ? (byte)1 : (byte)0);
        if (!bound) return;

        _channel.WriteUInt16(at + InstanceBone, (ushort)bone);
        BattleParticipantLayout.Write(_channel, at + InstanceActor, BattleParticipantReader.ReadActor((byte*)actor));
    }

    private bool IsInActorArray(nint actor, int entry)
    {
        (nint arrayBase, int count) = ActorArray.Shape;
        if (actor >= arrayBase && ActorArray.SlotOf(actor) < count) return true;

        if (!_reportedStrayBinding)
        {
            _reportedStrayBinding = true;
            _logger.Error($"[field-effects] fp entry {entry} is bound to actor 0x{actor:X}, outside FFX's actor array; it is published unbound.");
        }
        return false;
    }
}
