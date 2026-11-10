using System;
using System.Globalization;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Frame i (left to right, then top to bottom) is the video at i * EverySeconds.
public sealed record FrameStripImage(string Path, int Width, int Height, double EverySeconds, int Columns, int Frames);

// Bot: One image of a video's frames at a fixed interval, small enough to read, for picking where to trim.
internal sealed class FrameStrip(Ffmpeg ffmpeg)
{
    private const int    MaxFrames  = 24;
    private const int    MaxColumns = 6;
    private const int    FrameWidth = 320;
    private const double Step       = 0.25;

    public async Task<FrameStripImage> MakeAsync(string video, VideoInfo info, double seconds, string output, CancellationToken ct)
    {
        double every   = Math.Max(Step, Math.Ceiling(seconds / MaxFrames / Step) * Step);
        int    frames  = Math.Clamp((int)Math.Ceiling(seconds / every), 1, MaxFrames);
        int    columns = Math.Min(MaxColumns, frames);
        int    rows    = (frames + columns - 1) / columns;
        int    height  = (int)Math.Round(FrameWidth * (double)info.Height / info.Width / 2) * 2;

        string rate = (1 / every).ToString("0.####", CultureInfo.InvariantCulture);
        await ffmpeg.EncodeAsync($"-i \"{video}\" -vf \"fps={rate}:round=up,scale={FrameWidth}:{height},tile={columns}x{rows}\" -frames:v 1 -update 1 \"{output}\"", ct);
        return new FrameStripImage(output, FrameWidth * columns, height * rows, every, columns, frames);
    }
}
