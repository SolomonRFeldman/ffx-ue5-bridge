using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Sound says whether UE5's sound is being recorded; NoSound says why not when it was asked for.
public sealed record RecordingStarted(string Directory, uint? FfxTick, double Seconds, IReadOnlyList<string> Recording,
                                      IReadOnlyList<string> NoFrameYet, IReadOnlyList<string> NotRunning,
                                      IReadOnlyList<string> NotDisplayed, bool Sound, string? NoSound);

// Bot: Silent sound came out all zeros, as an editor started without au.DisableAppVolume plays while unfocused.
public sealed record RecordedSound(bool Silent, double? PeakDbfs);

// Bot: Master is the full-quality recording (deleted by the next start_recording) and Ticks a CSV of seconds,tick for the
// video's time; both are null on trims.
public sealed record RecordedVideo(string Source, string Path, int Width, int Height, double Seconds, long Bytes,
                                   FrameStripImage? Strip, string? Master, string? Ticks);

// Bot: Frozen lists the windows that never changed while recorded, so have no video. FfxTickEnd is FFX's tick when the
// recording stopped, null when FFX didn't tick during it or restarted. Sound is null for a recording without it.
public sealed record RecordingResult(string Directory, uint? FfxTickStart, uint? FfxTickEnd, IReadOnlyList<RecordedVideo> Videos,
                                     IReadOnlyList<string> Frozen, IReadOnlyList<string> NotRunning,
                                     IReadOnlyList<string> NotDisplayed, RecordedSound? Sound);

public sealed record TrimResult(string Directory, ClipRange Range, IReadOnlyList<RecordedVideo> Videos);

// Bot: A window's full-quality recording, how long it ran and the sound under it, which trim_recording cuts from.
internal sealed record RecordedMaster(string Source, string Path, double Seconds, AudioTrack? Sound);

internal sealed record RecordedMasters(string Directory, IReadOnlyList<RecordedMaster> Masters);

// Bot: The lease holder's recording of chosen windows, and of UE5's sound, into the capture folder. It runs while its
// starter drives with other calls and stops itself after its length unless stop_recording comes first; stop_recording or
// wait_for_recording then hands over AV1 mp4s small enough to share, with frame strips and tick maps. The lease ending
// discards a recording still going. The latest recording's masters stay, for trim_recording.
internal sealed class RecordingService(HarnessPaths paths, HarnessProcesses processes, FfxCommands ffx, Ffmpeg ffmpeg, ShareEncoder share,
                                       FrameStrip strips)
{
    public const int MaxSeconds = 60;

    private const int    MaxFps       = 60;
    private const string MasterSuffix     = ".master.mkv";
    private const string SoundMaster      = "sound.master.pcm";
    private const string AnyMasterPattern = "*.master.*";

    private static readonly TimeSpan FirstFrameWait     = TimeSpan.FromSeconds(3);
    private static readonly TimeSpan HarnessDeathMargin = TimeSpan.FromSeconds(10);
    private static readonly TimeSpan TickPoll           = TimeSpan.FromMilliseconds(4);
    private const double             FrameSeconds       = 1.0 / MaxFps;
    // Bot: Seeking a hair before a frame keeps it, as ffmpeg drops frames before the seek point.
    private const double             SeekMargin         = 0.0005;

    private readonly SemaphoreSlim _gate = new(1, 1);
    private RecordingSession? _current;
    private RecordedMasters?  _latest;

    public async Task<RecordingStarted> StartAsync(string client, string? label, int seconds, IReadOnlyList<string> sources, bool sound,
                                                   CancellationToken ct)
    {
        if (seconds is < 1 or > MaxSeconds) throw new HarnessException($"seconds must be 1 to {MaxSeconds}, not {seconds}");
        if (sources.Count == 0) throw new HarnessException($"pick at least one window: {string.Join(", ", CaptureWindows.AllSources)}");

        await _gate.WaitAsync(ct);
        try
        {
            // Bot: A discarded recording is gone once its windows stop; one that stopped itself and was never collected is
            // left as it is on disk.
            if (_current is { Discarded: true } discarded) await Task.WhenAny(discarded.Finished);
            if (_current is { Finished.IsCompleted: true }) _current = null;
            if (_current is { } running) throw new HarnessException($"the recording into {running.Directory} is still going; stop_recording or wait_for_recording first");

            (List<CaptureWindow> windows, List<string> notRunning, List<string> notDisplayed) = CaptureWindows.Find(processes, sources.Distinct());
            if (windows.Count == 0)
                throw new HarnessException(notDisplayed.Count == 0
                    ? $"none of {string.Join(", ", sources)} is running"
                    : $"none of {string.Join(", ", sources)} shows a window ({string.Join(", ", notDisplayed)} runs with none{(notRunning.Count > 0 ? $", {string.Join(", ", notRunning)} isn't running" : "")})");

            FfxSnapshot? ffxStart = await TickingSnapshotAsync(ct);
            string dir   = CaptureWindows.CreateFolder(paths, label);
            var          clock    = Stopwatch.StartNew();
            var recordings = new List<WindowRecording>();
            Process? ue5 = sound ? processes.ByName(HarnessProcesses.Editor).FirstOrDefault() : null;
            ProcessAudioRecording? soundRecording = null;
            try
            {
                if (ue5 != null) soundRecording = ProcessAudioRecording.Start(ue5.Id, Path.Combine(dir, SoundMaster), clock);
                foreach (CaptureWindow window in windows)
                    recordings.Add(ffmpeg.StartWindowRecording(window, Path.Combine(dir, window.Source + MasterSuffix), MaxFps,
                                                               TimeSpan.FromSeconds(seconds) + HarnessDeathMargin, clock));
            }
            catch
            {
                recordings.ForEach(r => r.Dispose());
                soundRecording?.Dispose();
                Directory.Delete(dir, recursive: true);
                throw;
            }

            var session = new RecordingSession(client, dir, ffxStart, recordings, soundRecording, notRunning, notDisplayed,
                                               TimeSpan.FromSeconds(seconds), clock);
            session.Finished = FinishAsync(session);
            _current = session;

            // Bot: Waiting for the first frames means whatever the starter does next is on the recording.
            try
            {
                await Task.WhenAny(Task.WhenAll(recordings.Select(r => r.FirstFrame)), Task.Delay(FirstFrameWait, ct));
            }
            finally
            {
                // Bot: The length counts from when the starter can drive, not from ffmpeg's launch.
                session.StartLength();
            }
            if (recordings.Where(r => r.ExitedUnasked).ToList() is { Count: > 0 } dead)
            {
                await UndoStartAsync(session);
                throw new HarnessException(string.Join("; ", dead.Select(r => $"recording {r.Source} failed as it started: {(r.Errors is { Length: > 0 } e ? e : "ffmpeg exited")}")));
            }
            if (recordings.Any(r => r.FirstFrame.IsCompleted)) DeleteMastersOutside(dir);
            return new RecordingStarted(dir, ffxStart?.Tick, seconds, recordings.Select(r => r.Source).ToList(),
                                        recordings.Where(r => !r.FirstFrame.IsCompleted).Select(r => r.Source).ToList(), notRunning, notDisplayed,
                                        soundRecording != null, sound && ue5 == null ? "UE5 isn't running" : null);
        }
        finally
        {
            _gate.Release();
        }
    }

    private async Task UndoStartAsync(RecordingSession session)
    {
        session.Discard();
        await Task.WhenAny(session.Finished);
        _current = null;
        Directory.Delete(session.Directory, recursive: true);
    }

    public Task<RecordingResult> StopAsync(string client, CancellationToken ct) => CollectAsync(client, stopNow: true, ct);

    public Task<RecordingResult> WaitForEndAsync(string client, CancellationToken ct) => CollectAsync(client, stopNow: false, ct);

    private async Task<RecordingResult> CollectAsync(string client, bool stopNow, CancellationToken ct)
    {
        RecordingSession session = _current ?? throw new HarnessException("no recording to collect; start_recording first");
        if (session.Client != client) throw new HarnessException($"the recording is {session.Client}'s");
        if (session.Discarded) throw new HarnessException($"the recording into {session.Directory} was discarded when its lease ended");

        if (stopNow) session.StopEarly();
        try
        {
            await Task.WhenAny(session.Finished).WaitAsync(ct);
        }
        catch (OperationCanceledException)
        {
            throw new HarnessException($"collecting the recording was interrupted, but the recording into {session.Directory} goes on; the next stop_recording or wait_for_recording collects it");
        }
        if (session.Discarded) throw new HarnessException($"the recording into {session.Directory} was discarded when its lease ended");

        // Bot: A failed recording is collected like a finished one, so the next start_recording isn't blocked by it, and
        // keeps whichever masters it made for trim_recording.
        await _gate.WaitAsync(CancellationToken.None);
        try
        {
            if (_current is { } newer && newer != session)
                throw new HarnessException($"the recording into {session.Directory} was replaced by the one into {newer.Directory} before it was collected");
            if (_current == session) _current = null;
            if (session.Masters.Count > 0) _latest = new RecordedMasters(session.Directory, session.Masters);
        }
        finally
        {
            _gate.Release();
        }
        return await session.Finished;
    }

    // Bot: A recording still going, or one that stopped itself and waits to be collected.
    public bool HoldsRecording => _current is { Discarded: false };

    // Bot: The lease ended, so nobody can collect the recording: it stops at once without encoding, its masters left for
    // the next start_recording to delete.
    public void Discard() => _current?.Discard();

    public async Task<TrimResult> TrimAsync(ClipRange range, CancellationToken ct)
    {
        if (range.From < 0 || range.To <= range.From) throw new HarnessException($"trim needs 0 <= from < to, not {range.From} to {range.To}");
        RecordedMasters latest = _latest ?? throw new HarnessException("no stopped recording to trim; stop_recording or wait_for_recording first");

        // Bot: Every window is checked before any is encoded, so a refusal wastes no encode.
        var cuts = new List<MasterCut>();
        foreach (RecordedMaster recorded in latest.Masters)
        {
            if (!File.Exists(recorded.Path))
                throw new HarnessException($"{recorded.Source}'s master is gone; a start_recording since deleted it");
            if (range.To > recorded.Seconds + FrameSeconds)
                throw new HarnessException($"{recorded.Source}'s recording is {recorded.Seconds:0.00}s long, so to can't be {range.To}");

            List<double> frames = await ffmpeg.FrameTimesAsync(recorded.Path, ct);
            if (frames.Count == 0) throw new HarnessException($"{recorded.Source}'s master has no frames");
            double showing = frames.LastOrDefault(t => t <= range.From, frames[0]);
            cuts.Add(new MasterCut(Math.Max(0, showing - SeekMargin), range.From, range.To));
        }

        var videos = new List<RecordedVideo>();
        for (int i = 0; i < latest.Masters.Count; i++)
        {
            RecordedMaster recorded = latest.Masters[i];
            string output = Path.Combine(latest.Directory, FormattableString.Invariant($"{recorded.Source}-{range.From:0.##}-{range.To:0.##}s.mp4"));
            try
            {
                long bytes = await share.EncodeCutAsync(recorded.Path, recorded.Sound, output, cuts[i], ct);
                VideoInfo info = await ffmpeg.ProbeAsync(output, ct) ?? throw new HarnessException($"{output} has no video after encoding");
                videos.Add(new RecordedVideo(recorded.Source, output, info.Width, info.Height, info.Seconds ?? range.Seconds, bytes, null, null, null));
            }
            catch (HarnessException e) when (videos.Count > 0)
            {
                throw new HarnessException($"{recorded.Source}: {e.Message}; finished anyway: {string.Join(", ", videos.Select(v => v.Path))}");
            }
        }
        return new TrimResult(latest.Directory, range, videos);
    }

    private async Task<RecordingResult> FinishAsync(RecordingSession session)
    {
        var      ticks = new List<(TimeSpan At, uint Tick)>();
        uint?    tickEnd = null;
        TimeSpan stoppedAt;
        try
        {
            bool stillOnStartFfx = await SampleTicksAsync(session, ticks);
            if (stillOnStartFfx && ticks.Count > 0) tickEnd = ticks[^1].Tick;
        }
        finally
        {
            stoppedAt = session.Clock.Elapsed;
            await Task.WhenAll(session.Windows.Select(w => w.StopAsync()));
            session.Windows.ForEach(w => w.Dispose());
            session.Sound?.Dispose();
        }

        var videos   = new List<RecordedVideo>();
        var frozen   = new List<string>();
        var failures = new List<string>();
        if (session.Sound?.Failure is { } soundFailure) failures.Add($"recording the sound failed: {soundFailure}");
        foreach (WindowRecording window in session.Windows)
        {
            if (session.Discarded) break;
            try
            {
                RecordedVideo? video = await ShareAsync(window, session, stoppedAt, ticks);
                if (video == null) frozen.Add(window.Source);
                else videos.Add(video);
            }
            catch (HarnessException e)
            {
                failures.Add($"{window.Source}: {e.Message}");
            }
            catch (OperationCanceledException) when (session.Discarded)
            {
                break;
            }
        }
        if (failures.Count > 0) throw new HarnessException(FailureMessage(failures, videos, session.Masters));
        RecordedSound? sound = session.Sound is { } recordedSound ? new RecordedSound(recordedSound.PeakDbfs == null, recordedSound.PeakDbfs) : null;
        return new RecordingResult(session.Directory, session.FfxStart?.Tick, tickEnd, videos, frozen, session.NotRunning, session.NotDisplayed, sound);
    }

    private static string FailureMessage(List<string> failures, List<RecordedVideo> videos, List<RecordedMaster> masters)
    {
        string message = string.Join("; ", failures);
        if (videos.Count > 0) message += $"; finished anyway: {string.Join(", ", videos.Select(v => v.Path))}";
        if (masters.Count > 0) message += $"; trim_recording can still cut {string.Join(", ", masters.Select(m => m.Source))} from the masters";
        return message;
    }

    // Bot: FFX's tick against the recording's clock, until the recording's length is up or it's stopped early. It follows
    // one FFX session: the one ticking at the start, or else the first seen ticking after it (FFX stalls through a map
    // load). A closed FFX's snapshot stays as it last was, so its tick just stops changing; a restarted one is a new
    // session whose ticks would restart the count, so sampling ends there, as it does when a read fails. Returns whether
    // it still followed its session at the end.
    private async Task<bool> SampleTicksAsync(RecordingSession session, List<(TimeSpan At, uint Tick)> ticks)
    {
        using var stop = CancellationTokenSource.CreateLinkedTokenSource(session.StopEarlyToken, session.LengthUpToken);
        uint?        following = session.FfxStart?.Session;
        FfxSnapshot? before    = null;
        bool         ended     = false;
        uint?        last      = null;
        while (!stop.IsCancellationRequested)
        {
            if (!ended)
            {
                try
                {
                    FfxSnapshot now = ffx.LastSnapshot();
                    if (following == null)
                    {
                        if (before is { } seen && now.Session == seen.Session && now.Tick != seen.Tick) following = now.Session;
                        else before = now;
                    }
                    if (following != null && now.Session != following) ended = true;
                    else if (following != null && now.Tick != last)
                    {
                        ticks.Add((session.Clock.Elapsed, now.Tick));
                        last = now.Tick;
                    }
                }
                catch (HarnessException)
                {
                    ended = following != null;
                }
            }
            try { await Task.Delay(TickPoll, stop.Token); }
            catch (OperationCanceledException) { }
        }
        return following != null && !ended;
    }

    // Bot: A recording with no frames and no ffmpeg complaint is a window that never changed; with one, ffmpeg failed.
    private async Task<RecordedVideo?> ShareAsync(WindowRecording window, RecordingSession session, TimeSpan stoppedAt,
                                                  List<(TimeSpan At, uint Tick)> ticks)
    {
        VideoInfo? master = await ffmpeg.ProbeAsync(window.Path, session.DiscardedToken);
        if (master == null)
        {
            if (File.Exists(window.Path)) File.Delete(window.Path);
            if (window.Errors.Length > 0) throw new HarnessException($"recording {window.Source} failed: {window.Errors}");
            return null;
        }

        TimeSpan videoStart = window.VideoStart ?? TimeSpan.Zero;
        double   lastFrame  = (await ffmpeg.FrameTimesAsync(window.Path, session.DiscardedToken)).DefaultIfEmpty(0).Last();
        double   recorded   = Math.Max((stoppedAt - videoStart).TotalSeconds, lastFrame + FrameSeconds);
        AudioTrack? sound   = SoundUnder(session.Sound, videoStart);
        session.Masters.Add(new RecordedMaster(window.Source, window.Path, recorded, sound));

        string output = Path.Combine(session.Directory, window.Source + ".mp4");
        long   bytes  = await share.EncodeAsync(window.Path, sound, output, recorded, recorded - lastFrame - FrameSeconds, session.DiscardedToken);
        VideoInfo info = await ffmpeg.ProbeAsync(output, session.DiscardedToken) ?? throw new HarnessException($"{output} has no video after encoding");
        double length = info.Seconds ?? recorded;
        FrameStripImage strip = await strips.MakeAsync(output, info, length, Path.Combine(session.Directory, window.Source + "-strip.png"), session.DiscardedToken);
        string? tickMap = ticks.Count == 0 ? null : WriteTickMap(Path.Combine(session.Directory, window.Source + "-ticks.csv"), ticks, videoStart, length);
        return new RecordedVideo(window.Source, output, info.Width, info.Height, length, bytes, strip, window.Path, tickMap);
    }

    // Bot: A sound that failed or never got a packet goes in no video.
    private static AudioTrack? SoundUnder(ProcessAudioRecording? sound, TimeSpan videoStart)
        => sound is { Failure: null, StartSeconds: { } start } ? new AudioTrack(sound.Path, start - videoStart.TotalSeconds) : null;

    // Bot: Each row is the tick FFX was on from that many seconds into the video; the first row is the tick at 0, or at FFX's
    // first tick when it was stalled as the video started.
    private static string WriteTickMap(string path, List<(TimeSpan At, uint Tick)> ticks, TimeSpan videoStart, double length)
    {
        var rows = new List<string> { "seconds,tick" };
        int first = Math.Max(0, ticks.FindLastIndex(t => t.At <= videoStart));
        for (int i = first; i < ticks.Count; i++)
        {
            double seconds = Math.Max(0, (ticks[i].At - videoStart).TotalSeconds);
            if (seconds > length) break;
            rows.Add(FormattableString.Invariant($"{seconds:0.000},{ticks[i].Tick}"));
        }
        File.WriteAllLines(path, rows);
        return path;
    }

    // Bot: Masters run to hundreds of MB, so only the latest recording keeps them; a new one deletes the rest once it has
    // really started.
    private void DeleteMastersOutside(string keep)
    {
        _latest = null;
        foreach (string master in Directory.EnumerateFiles(paths.CaptureDir, AnyMasterPattern, SearchOption.AllDirectories))
            if (!string.Equals(Path.GetFullPath(Path.GetDirectoryName(master)!), Path.GetFullPath(keep), StringComparison.OrdinalIgnoreCase))
                File.Delete(master);
    }

    private async Task<FfxSnapshot?> TickingSnapshotAsync(CancellationToken ct) => await ffx.IsTickingAsync(ct) ? ffx.LastSnapshot() : null;
}

// Bot: A recording in progress. Finished runs from the start: it samples ticks until the length is up or StopEarly,
// then stops the windows and encodes, unless discarded. Masters fills as each window's master is probed.
internal sealed class RecordingSession(string client, string directory, FfxSnapshot? ffxStart, List<WindowRecording> windows,
                                       ProcessAudioRecording? sound, List<string> notRunning, List<string> notDisplayed, TimeSpan length, Stopwatch clock)
{
    private readonly CancellationTokenSource _stopEarly = new();
    private readonly CancellationTokenSource _discarded = new();
    private readonly CancellationTokenSource _lengthUp  = new();

    public string                Client         => client;
    public string                Directory      => directory;
    public FfxSnapshot?          FfxStart       => ffxStart;
    public List<WindowRecording> Windows        => windows;
    public ProcessAudioRecording? Sound         => sound;
    public List<string>          NotRunning     => notRunning;
    public List<string>          NotDisplayed   => notDisplayed;
    public TimeSpan              Length         => length;
    public Stopwatch             Clock          => clock;
    public CancellationToken     StopEarlyToken => _stopEarly.Token;
    public CancellationToken     LengthUpToken  => _lengthUp.Token;
    public bool                  Discarded      => _discarded.IsCancellationRequested;
    public CancellationToken     DiscardedToken => _discarded.Token;
    public List<RecordedMaster>  Masters        { get; } = [];
    public Task<RecordingResult> Finished       { get; set; } = Task.FromException<RecordingResult>(new InvalidOperationException("not started"));

    public void StopEarly() => _stopEarly.Cancel();

    public void StartLength() => _lengthUp.CancelAfter(length);

    public void Discard()
    {
        _discarded.Cancel();
        _stopEarly.Cancel();
    }
}
