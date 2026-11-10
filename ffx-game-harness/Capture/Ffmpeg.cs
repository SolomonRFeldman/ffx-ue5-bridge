using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record VideoInfo(int Width, int Height, double? Seconds);

// Bot: ffmpeg and ffprobe from PATH. Window recording uses gfxcapture (Windows.Graphics.Capture), new in ffmpeg 8.
internal sealed class Ffmpeg
{
    private const int ErrorLinesShown = 8;

    public WindowRecording StartWindowRecording(CaptureWindow window, string path, int maxFps, TimeSpan longest, Stopwatch clock)
    {
        // Bot: Frames go from the capture to NVENC on the GPU; downloading 1440p frames to the CPU halves the frame rate.
        // width/height -2 round the window down to even sizes, which the encoder needs. Frames keep the times the window
        // showed them, so a stall is a gap. -t only bounds a live window if the harness dies: a window that stops
        // changing stops sending frames, so the harness ends the recording itself.
        string arguments = "-hide_banner -loglevel warning -y -progress pipe:1 -stats_period 0.1 "
                         + $"-filter_complex gfxcapture=hwnd={window.Window}:max_framerate={maxFps}:capture_cursor=0:width=-2:height=-2 "
                         + $"-t {longest.TotalSeconds:0} -fps_mode passthrough -c:v hevc_nvenc -preset p4 -tune hq -rc constqp -qp 20 \"{path}\"";
        Process process = Start(Locate("ffmpeg"), arguments, redirectInput: true);
        return new WindowRecording(window.Source, path, process, clock);
    }

    public async Task EncodeAsync(string arguments, CancellationToken ct)
    {
        using Process process = Start(Locate("ffmpeg"), "-hide_banner -loglevel error -nostdin -y " + arguments, redirectInput: false);
        process.PriorityClass = ProcessPriorityClass.BelowNormal;
        await FinishAsync(process, "ffmpeg", ct);
    }

    // Bot: Each video frame's time in seconds, earliest first.
    public async Task<List<double>> FrameTimesAsync(string path, CancellationToken ct)
    {
        using Process process = Start(Locate("ffprobe"), $"-v error -select_streams v:0 -show_entries packet=pts_time -of csv=p=0 \"{path}\"", redirectInput: false);
        string times = await FinishAsync(process, "ffprobe", ct);
        return times.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries)
                    .Select(t => double.TryParse(t, System.Globalization.CultureInfo.InvariantCulture, out double s) ? s : 0)
                    .Order().ToList();
    }

    // Bot: null when the file holds no video frames, as a recording of a window that never changed doesn't.
    public async Task<VideoInfo?> ProbeAsync(string path, CancellationToken ct)
    {
        if (!File.Exists(path)) return null;
        using Process process = Start(Locate("ffprobe"),
            $"-v quiet -select_streams v:0 -show_entries stream=width,height:format=duration -of json \"{path}\"", redirectInput: false);
        string json;
        try
        {
            json = await FinishAsync(process, "ffprobe", ct);
        }
        catch (HarnessException)
        {
            return null;
        }

        using JsonDocument probe = JsonDocument.Parse(json);
        if (!probe.RootElement.TryGetProperty("streams", out JsonElement streams) || streams.GetArrayLength() == 0) return null;
        JsonElement stream = streams[0];
        double? seconds = probe.RootElement.TryGetProperty("format", out JsonElement format)
                       && format.TryGetProperty("duration", out JsonElement duration)
                       && double.TryParse(duration.GetString(), System.Globalization.CultureInfo.InvariantCulture, out double parsed) ? parsed : null;
        return new VideoInfo(stream.GetProperty("width").GetInt32(), stream.GetProperty("height").GetInt32(), seconds);
    }

    private static string Locate(string tool)
    {
        string? found = (Environment.GetEnvironmentVariable("PATH") ?? "")
                        .Split(Path.PathSeparator, StringSplitOptions.RemoveEmptyEntries)
                        .Select(dir => Path.Combine(dir, tool + ".exe"))
                        .FirstOrDefault(File.Exists);
        return found ?? throw new HarnessException($"{tool} isn't on the daemon's PATH; recording needs ffmpeg 8 or later (scoop install ffmpeg)");
    }

    private static Process Start(string exe, string arguments, bool redirectInput)
        => Process.Start(new ProcessStartInfo(exe, arguments)
           {
               UseShellExecute        = false,
               CreateNoWindow         = true,
               RedirectStandardInput  = redirectInput,
               RedirectStandardOutput = true,
               RedirectStandardError  = true,
           }) ?? throw new HarnessException($"couldn't start {exe}");

    private static async Task<string> FinishAsync(Process process, string tool, CancellationToken ct)
    {
        Task<string> output = process.StandardOutput.ReadToEndAsync(CancellationToken.None);
        Task<string> errors = process.StandardError.ReadToEndAsync(CancellationToken.None);
        try
        {
            await process.WaitForExitAsync(ct);
        }
        catch (OperationCanceledException)
        {
            process.Kill(entireProcessTree: true);
            throw;
        }
        if (process.ExitCode != 0)
            throw new HarnessException($"{tool} failed (exit {process.ExitCode}): {LastLines(await errors)}");
        return await output;
    }

    public static string LastLines(string text)
        => string.Join("\n", text.Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries).TakeLast(ErrorLinesShown));
}

// Bot: One window being recorded by its own ffmpeg, until StopAsync. FirstFrame completes when ffmpeg's progress
// report counts a frame; a window that never changes never sends one.
internal sealed class WindowRecording : IDisposable
{
    private static readonly TimeSpan QuitGrace = TimeSpan.FromSeconds(5);

    private readonly string               _source;
    private readonly string               _path;
    private readonly Process              _process;
    private readonly Stopwatch            _clock;
    private readonly Task<string>         _errors;
    private readonly Task                 _output;
    private readonly TaskCompletionSource _firstFrame = new(TaskCreationOptions.RunContinuationsAsynchronously);

    private TimeSpan?     _videoStart;
    private volatile bool _stopping;
    private volatile bool _exitedUnasked;

    public WindowRecording(string source, string path, Process process, Stopwatch clock)
    {
        _source  = source;
        _path    = path;
        _process = process;
        _clock   = clock;
        _errors  = process.StandardError.ReadToEndAsync(CancellationToken.None);
        _output  = WatchProgressAsync();
    }

    public string Source     => _source;
    public string Path       => _path;
    public Task   FirstFrame => _firstFrame.Task;

    // Bot: ffmpeg quit before StopAsync asked it to: it failed, or the window closed.
    public bool ExitedUnasked => _exitedUnasked;

    // Bot: Where the video's time 0 falls on the recording's clock, within a frame or two: each progress report puts the
    // newest frame's time against when it arrived, and the earliest such pairing has the least delay in it.
    public TimeSpan? VideoStart => _videoStart;

    private async Task WatchProgressAsync()
    {
        while (await _process.StandardOutput.ReadLineAsync() is { } line)
        {
            if (line.StartsWith("frame=") && int.TryParse(line.AsSpan("frame=".Length), out int frames) && frames > 0)
                _firstFrame.TrySetResult();
            else if (line.StartsWith("out_time_us=") && long.TryParse(line.AsSpan("out_time_us=".Length), out long outTime) && outTime >= 0)
            {
                TimeSpan start = _clock.Elapsed - TimeSpan.FromMicroseconds(outTime);
                if (_videoStart == null || start < _videoStart) _videoStart = start;
            }
        }
        _exitedUnasked = !_stopping;
    }

    // Bot: ffmpeg finishes the file when it reads q, but only between frames: one still waiting for its first frame
    // never reads it, so it's killed. A killed recording keeps every frame up to the last half second or so.
    public async Task StopAsync()
    {
        _stopping = true;
        if (!_process.HasExited)
        {
            try
            {
                await _process.StandardInput.WriteAsync('q');
                _process.StandardInput.Close();
            }
            catch (IOException) { }
        }

        using var grace = new CancellationTokenSource(QuitGrace);
        try
        {
            await _process.WaitForExitAsync(grace.Token);
        }
        catch (OperationCanceledException)
        {
            _process.Kill(entireProcessTree: true);
            await _process.WaitForExitAsync(CancellationToken.None);
        }
        await Task.WhenAll(_errors, _output);
    }

    public string Errors => _errors.IsCompletedSuccessfully ? Ffmpeg.LastLines(_errors.Result) : "";

    public void Dispose()
    {
        if (!_process.HasExited) _process.Kill(entireProcessTree: true);
        _process.Dispose();
    }
}
