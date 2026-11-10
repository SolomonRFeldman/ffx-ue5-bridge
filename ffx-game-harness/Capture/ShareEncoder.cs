using System;
using System.Globalization;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record ClipRange(double From, double To)
{
    public double Seconds => To - From;
}

// Bot: From..To seconds into a master, read from SeekTo: just before the frame showing at From.
public sealed record MasterCut(double SeekTo, double From, double To);

// Bot: Turns a recording's master, or a stretch of it, into an AV1 mp4 under Discord's 20 MB upload limit, at full
// size and rate.
internal sealed class ShareEncoder(Ffmpeg ffmpeg)
{
    public const long LimitBytes = 20_000_000;

    // Bot: SVT-AV1's capped CRF overshoots its max bitrate by up to ~30% on short, detailed clips, so the first try aims
    // low and a clip still over the limit is encoded once more with the cap scaled down by what it overshot.
    private const double FirstTryShare = 0.75;
    private const double RetryShare    = 0.9;
    private const int    CeilingKbps   = 12_000;
    private const int    Crf           = 30;
    private const int    Preset        = 8;
    private const int    CutFps        = 60;

    // Bot: Frames keep their recorded times, so stalls stay gaps. A window that stopped changing sent no frames after,
    // so its last frame is held for tailHold to make the clip last as long as the recording did.
    public Task<long> EncodeAsync(string master, string output, double seconds, double tailHold, CancellationToken ct)
    {
        string hold = tailHold <= 0 ? "" : string.Create(CultureInfo.InvariantCulture, $"-vf tpad=stop_mode=clone:stop_duration={tailHold:0.###} ");
        return EncodeUnderLimitAsync($"-i \"{master}\" {hold}", output, seconds, ct);
    }

    // Bot: A stretch of the master as the window showed it: it opens on the frame showing at From and holds the one
    // showing at To, however long the window was still around either. The first tpad holds the master's last frame past
    // To for a still tail, fps fills the stills with copies so trim can cut inside them, mpdecimate drops those copies
    // again so stills stay gaps, and the last tpad's one clone lands at the trim's end, which makes the clip end there.
    public Task<long> EncodeCutAsync(string master, string output, MasterCut cut, CancellationToken ct)
    {
        double seconds = cut.To - cut.From;
        string filters = string.Create(CultureInfo.InvariantCulture,
            $"setpts=max(0\\,PTS-{cut.From - cut.SeekTo:0.######}/TB),tpad=stop_mode=clone:stop_duration={seconds:0.######},fps={CutFps},"
          + $"trim=end={seconds - 1.0 / CutFps:0.######},mpdecimate=hi=0:lo=0:frac=0,tpad=stop_mode=clone:stop=1");
        string input = string.Create(CultureInfo.InvariantCulture, $"-ss {cut.SeekTo:0.######} -t {cut.To - cut.SeekTo:0.######} -i \"{master}\" -vf \"{filters}\" ");
        return EncodeUnderLimitAsync(input, output, seconds, ct);
    }

    private async Task<long> EncodeUnderLimitAsync(string input, string output, double seconds, CancellationToken ct)
    {
        int kbps = Math.Min(CeilingKbps, (int)(LimitBytes * 8 * FirstTryShare / seconds / 1000));
        long size = await EncodeAtAsync(input, output, kbps, ct);
        if (size <= LimitBytes) return size;

        kbps = (int)(kbps * RetryShare * LimitBytes / size);
        size = await EncodeAtAsync(input, output, kbps, ct);
        if (size > LimitBytes)
            throw new HarnessException($"{output} came out at {size / 1e6:0.0} MB even with a {kbps} kbps cap, over the {LimitBytes / 1e6:0} MB limit");
        return size;
    }

    private async Task<long> EncodeAtAsync(string input, string output, int kbps, CancellationToken ct)
    {
        await ffmpeg.EncodeAsync($"{input}-fps_mode passthrough -c:v libsvtav1 -preset {Preset} -crf {Crf} -svtav1-params mbr={kbps} "
                               + $"-pix_fmt yuv420p -movflags +faststart \"{output}\"", ct);
        return new FileInfo(output).Length;
    }
}
