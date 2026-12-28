using System;
using System.IO.MemoryMappedFiles;

using Fahrenheit;

using static FfxUe5.GameHarnessLayout;

namespace FfxUe5;

internal readonly record struct GameHarnessRequest(GameHarnessCommand Kind, uint[] Args);

// Bot: Mod side of FFX_UE5_GameHarness: publishes the tick and game snapshot, takes one harness command at a time.
internal sealed class GameHarnessChannel
{
    private readonly SharedMemoryChannel _channel = new();
    private readonly SnapshotTextChannel _text    = new();

    private uint      _tick;
    private uint      _snapshotVersion;
    private uint      _handledSeq;

    public bool IsOpen => _channel.IsOpen;

    public void Open(FhLogger logger)
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);
        if (!_channel.IsOpen) return;
        _text.Open(logger);

        // Bot: The harness keeps the section alive across game restarts: an existing request is an old one, and the
        // tick carries on from the last run so the harness only ever sees it increase.
        _handledSeq      = _channel.ReadUInt32(OffRequestSeq);
        _tick            = _channel.ReadUInt32(OffTick);
        _snapshotVersion = _channel.ReadUInt32(OffSnapshotVersion) & ~1u;

        _channel.WriteUInt32(OffLayoutVersion, LayoutVersion);
        _channel.WriteUInt32(OffSession, (uint)Random.Shared.Next(1, int.MaxValue));
    }

    // Bot: An odd version has the harness wait for Publish.
    public void BeginPublish()
    {
        if (_channel.IsOpen) _channel.WriteUInt32(OffSnapshotVersion, _snapshotVersion |= 1);
    }

    public void Publish(GameHarnessSnapshot snapshot)
    {
        if (!_channel.IsOpen) return;

        _text.Publish(new SnapshotPayload(snapshot.LevelName, snapshot.Choice?.Options ?? [], snapshot.Pick, snapshot.Results, snapshot.Frames));

        _channel.WriteUInt16(OffRoomId,           snapshot.RoomId);
        _channel.WriteUInt16(OffMapNo,            snapshot.MapNo);
        _channel.WriteUInt16(OffStoryProgress,    snapshot.StoryProgress);
        _channel.WriteByte  (OffInBattle,         snapshot.InBattle ? (byte)1 : (byte)0);
        _channel.WriteUInt32(OffEventId,          (uint)snapshot.EventId);
        _channel.WriteUInt32(OffScriptTicksLeft,  snapshot.ScriptTicksLeft);
        _channel.WriteUInt32(OffScriptedPolls,    snapshot.ScriptedPolls);
        _channel.WriteUInt32(OffTextSession,      _text.Session);
        _channel.WriteUInt32(OffTextGeneration,   _text.Generation);
        _channel.WriteByte  (OffChoiceWindow,     snapshot.Choice?.Window ?? NoChoice);
        _channel.WriteByte  (OffChoiceCursor,     snapshot.Choice?.Cursor ?? 0);
        _channel.WriteByte  (OffBattleState,      snapshot.BattleState);
        _channel.WriteByte  (OffSteerState,       (byte)snapshot.Steer);
        _channel.WriteByte  (OffEncounterRate,    snapshot.EncounterRate);
        _channel.WriteSingle(OffStickForwardYaw,  snapshot.StickForwardYaw);
        _channel.WriteByte  (OffPlayerPresent,    snapshot.Player is null ? (byte)0 : (byte)1);
        if (snapshot.Player is PlayerPose player)
        {
            _channel.WriteInt16(OffPlayerTriangle, player.Triangle);
            _channel.WriteSingle(OffPlayerX,        player.Position.X);
            _channel.WriteSingle(OffPlayerY,        player.Position.Y);
            _channel.WriteSingle(OffPlayerZ,        player.Position.Z);
            _channel.WriteSingle(OffPlayerFacing,   player.Facing);
        }
        foreach (GroundPlace place in snapshot.BattlePlaces) WritePlace(place);
        _channel.WriteUInt32(OffSnapshotVersion, ++_snapshotVersion);

        _channel.WriteUInt32(OffTick, ++_tick);
    }

    private void WritePlace(GroundPlace place)
    {
        int at = OffBattlePlaces + place.Chr * BattlePlaceSize;
        _channel.WriteSingle(at,     place.X);
        _channel.WriteSingle(at + 4, place.Z);
        _channel.WriteSingle(at + 8, place.Facing);
    }

    public GameHarnessRequest? TakeRequest()
    {
        if (!_channel.IsOpen) return null;

        uint seq = _channel.ReadUInt32(OffRequestSeq);
        if (seq == _handledSeq) return null;

        _handledSeq = seq;
        var args = new uint[ArgCount];
        for (int i = 0; i < ArgCount; i++) args[i] = _channel.ReadUInt32(OffArgs + i * sizeof(uint));
        return new GameHarnessRequest((GameHarnessCommand)_channel.ReadUInt32(OffCommandKind), args);
    }

    public void Respond(GameHarnessResponse code)
    {
        if (!_channel.IsOpen) return;

        _channel.WriteUInt32(OffResponseCode, (uint)code);
        _channel.WriteUInt32(OffResponseTick, _tick + 1);
        _channel.WriteUInt32(OffResponseSeq, _handledSeq);
    }
}
