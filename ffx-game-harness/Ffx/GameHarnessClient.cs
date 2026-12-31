using System;
using System.Diagnostics;
using System.IO.MemoryMappedFiles;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

using static FfxUe5.GameHarnessLayout;

namespace FfxGameHarness;

// Bot: Harness side of FFX_UE5_GameHarness: reads the tick and snapshot, sends one command at a time, and waits in
// game ticks. A tick that stops advancing for StallTimeout means FFX is gone or hung, never a slow wait. Anything that
// needs FFX running first releases a fresh FFX's boot hold.
internal sealed class GameHarnessClient : IDisposable
{
    private readonly FrameGateClient _frameGate;

    private static readonly TimeSpan PollInterval    = TimeSpan.FromMilliseconds(4);
    private static readonly TimeSpan StallTimeout    = TimeSpan.FromSeconds(15);
    private static readonly TimeSpan ResponseTimeout = TimeSpan.FromSeconds(5);

    // Bot: FFX finishes a publish in microseconds, so one still open after this means FFX stopped inside it.
    private static readonly TimeSpan PublishTimeout  = TimeSpan.FromSeconds(1);

    // Bot: A second's margin on a wait for something FFX has a known number of ticks to do.
    public const uint SlackTicks = 30;

    private readonly MemoryMappedFile         _mmf;
    private readonly MemoryMappedViewAccessor _view;
    private readonly SemaphoreSlim            _send = new(1, 1);
    private readonly SnapshotTextReader       _text = new();
    private readonly BattleReportReader       _battle = new();
    private BattleReport?                     _lastBattle;

    public GameHarnessClient(FrameGateClient frameGate)
    {
        _frameGate = frameGate;
        _mmf  = MemoryMappedFile.CreateOrOpen(MmfName, MmfSize);
        _view = _mmf.CreateViewAccessor(0, MmfSize);
    }

    public uint Tick    => _view.ReadUInt32(OffTick);
    public uint Session => _view.ReadUInt32(OffSession);

    public FfxSnapshot Read()
    {
        long started = Stopwatch.GetTimestamp();
        while (true)
        {
            if (Stopwatch.GetElapsedTime(started) > PublishTimeout)
                throw new HarnessException("FFX stopped while publishing its snapshot; start_ffx again");

            uint before = _view.ReadUInt32(OffSnapshotVersion);
            if ((before & 1) != 0) continue;

            uint textSession    = _view.ReadUInt32(OffTextSession);
            uint textGeneration = _view.ReadUInt32(OffTextGeneration);
            byte choiceWindow   = _view.ReadByte(OffChoiceWindow);
            byte choiceCursor   = _view.ReadByte(OffChoiceCursor);
            bool inBattle       = _view.ReadByte(OffInBattle) != 0;
            var snapshot = new FfxSnapshot(
                Tick,
                Session,
                "",
                _view.ReadUInt16(OffRoomId),
                _view.ReadUInt16(OffMapNo),
                _view.ReadUInt16(OffStoryProgress),
                _view.ReadInt32(OffEventId),
                inBattle,
                _view.ReadUInt32(OffScriptTicksLeft),
                _view.ReadUInt32(OffScriptedPolls),
                null,
                ReadPlayer(),
                _view.ReadByte(OffBattleState),
                ((SteerState)_view.ReadByte(OffSteerState)).ToString(),
                EncounterRates.Name(_view.ReadByte(OffEncounterRate)),
                null,
                null,
                null,
                inBattle ? ReadBattlePlaces() : []);

            if (_view.ReadUInt32(OffSnapshotVersion) != before) continue;

            // Bot: Null while FFX has published newer text than this snapshot; the snapshot naming it follows within the tick.
            SnapshotText? text = ReadText(before, textSession, textGeneration);
            if (text == null) continue;

            BattleReport? battle = inBattle ? ReadBattle(text.Pick) : null;
            if (_view.ReadUInt32(OffSnapshotVersion) != before) continue;

            return snapshot with
            {
                Level      = text.Level,
                MenuChoice = choiceWindow == NoChoice ? null : new MenuChoice(choiceWindow, MenuNames.Of(choiceWindow), choiceCursor, text.Options),
                Battle     = battle is null ? null : BattleViews.From(battle),
                Results    = text.Results,
                Frames     = text.Frames,
            };
        }
    }

    // Bot: A closed FFX's snapshot stays as it last was, its battle too.
    private BattleReport? ReadBattle(TargetPick? pick)
    {
        try { return _lastBattle = _battle.Read(pick); }
        catch (FfxGoneException) { return _lastBattle; }
    }

    private SnapshotText? ReadText(uint snapshotVersion, uint session, uint generation)
    {
        if (generation != 0) return _text.At(session, generation);
        if (snapshotVersion == 0) return SnapshotText.None;
        throw new HarnessException("FFX publishes snapshots without their text; see FfxUe5.GameHarnessModule.log");
    }

    private GroundPlace[] ReadBattlePlaces()
    {
        var places = new GroundPlace[BattleChrCount];
        for (int chr = 0; chr < places.Length; chr++)
        {
            int at = OffBattlePlaces + chr * BattlePlaceSize;
            places[chr] = new GroundPlace(_view.ReadSingle(at), _view.ReadSingle(at + 4), _view.ReadSingle(at + 8));
        }
        return places;
    }

    private PlayerState? ReadPlayer()
    {
        if (_view.ReadByte(OffPlayerPresent) == 0) return null;

        float yaw = _view.ReadSingle(OffStickForwardYaw);
        return new PlayerState(
            MathF.Round(_view.ReadSingle(OffPlayerX), 1),
            MathF.Round(_view.ReadSingle(OffPlayerY), 1),
            MathF.Round(_view.ReadSingle(OffPlayerZ), 1),
            MathF.Round(_view.ReadSingle(OffPlayerFacing), 2),
            _view.ReadInt16(OffPlayerTriangle),
            float.IsFinite(yaw) ? MathF.Round(yaw, 2) : null);
    }

    public async Task<bool> IsTickingAsync(TimeSpan window, CancellationToken ct)
    {
        uint start = Tick;
        var clock = Stopwatch.StartNew();
        while (clock.Elapsed < window)
        {
            if (Tick != start) return true;
            await Task.Delay(PollInterval, ct);
        }
        return false;
    }

    public async Task RequireTickingAsync(CancellationToken ct)
    {
        _frameGate.ReleaseBootHold();

        // Bot: Long enough to ride out a map load, which stalls the game loop for several seconds.
        if (!await IsTickingAsync(TimeSpan.FromSeconds(10), ct))
            throw new HarnessException($"FFX isn't ticking: it isn't running, is paused in a hang, or wasn't launched with {LaunchFlag} set (start_ffx sets it)");

        RequireLayout();
    }

    // Bot: False before any FFX has published, and once the one that did has exited.
    public bool IsPublishing => _view.ReadUInt32(OffLayoutVersion) != 0 && _text.IsLive;

    public void RequireLayout()
    {
        uint layout = _view.ReadUInt32(OffLayoutVersion);
        if (layout != LayoutVersion)
            throw new HarnessException($"FFX's game harness is layout v{layout}, the harness reads v{LayoutVersion}: merge main into the checkout FFX's mod was built in and rebuild it");
    }

    // Bot: Returns the tick the command's effects first show in.
    public async Task<uint> SendAsync(GameHarnessCommand kind, uint[] args, CancellationToken ct)
    {
        await RequireTickingAsync(ct);
        await _send.WaitAsync(ct);
        try
        {
            uint seq = WriteRequest(kind, args);

            var clock = Stopwatch.StartNew();
            while (_view.ReadUInt32(OffResponseSeq) != seq)
            {
                if (clock.Elapsed > ResponseTimeout)
                {
                    // Bot: FFX takes the newest request when its loop resumes, so a ReleaseInput in place of the unanswered
                    // command keeps it from running late.
                    WriteRequest(GameHarnessCommand.ReleaseInput, []);
                    throw new HarnessException($"FFX didn't answer {kind} within {ResponseTimeout.TotalSeconds:0}s");
                }
                await Task.Delay(PollInterval, ct);
            }

            var code = (GameHarnessResponse)_view.ReadUInt32(OffResponseCode);
            if (code != GameHarnessResponse.Accepted)
                throw new HarnessException($"FFX {(code == GameHarnessResponse.Rejected ? "rejected" : "failed")} {kind}; see FfxUe5.GameHarnessModule.log");

            return _view.ReadUInt32(OffResponseTick);
        }
        finally
        {
            _send.Release();
        }
    }

    // Bot: Releases scripted input without waiting on FFX, which may be stalled: it takes this in place of any unanswered
    // command when its loop resumes.
    public async Task AbandonInputAsync()
    {
        await _send.WaitAsync();
        try
        {
            WriteRequest(GameHarnessCommand.ReleaseInput, []);
        }
        finally
        {
            _send.Release();
        }
    }

    private uint WriteRequest(GameHarnessCommand kind, uint[] args)
    {
        uint seq = _view.ReadUInt32(OffRequestSeq) + 1;
        _view.Write(OffCommandKind, (uint)kind);
        for (int i = 0; i < ArgCount; i++) _view.Write(OffArgs + i * sizeof(uint), i < args.Length ? args[i] : 0u);
        Thread.MemoryBarrier();
        _view.Write(OffRequestSeq, seq);
        return seq;
    }

    public async Task<FfxSnapshot> WaitUntilAsync(Func<FfxSnapshot, bool> done, uint maxTicks, string what, CancellationToken ct)
    {
        await RequireTickingAsync(ct);

        uint start = Tick, last = start;
        var sinceTick = Stopwatch.StartNew();
        while (true)
        {
            FfxSnapshot snapshot = Read();
            if (done(snapshot)) return snapshot;

            if (snapshot.Tick != last)
            {
                last = snapshot.Tick;
                sinceTick.Restart();
            }
            if (snapshot.Tick - start >= maxTicks)
                throw new HarnessException($"{what} didn't happen within {maxTicks} ticks; now: level '{snapshot.Level}', room {snapshot.RoomId}, tick {snapshot.Tick}");
            if (sinceTick.Elapsed > StallTimeout)
                throw new HarnessException($"FFX stopped ticking for {StallTimeout.TotalSeconds:0}s while waiting for {what}");

            await Task.Delay(PollInterval, ct);
        }
    }

    public void Dispose()
    {
        _text.Dispose();
        _view.Dispose();
        _mmf.Dispose();
    }
}
