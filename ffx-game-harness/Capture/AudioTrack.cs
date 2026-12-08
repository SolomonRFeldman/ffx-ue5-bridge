namespace FfxGameHarness;

// Bot: A recording's sound: raw 48 kHz stereo s16le PCM whose first sample plays Start seconds into the video it goes with.
public sealed record AudioTrack(string Path, double Start)
{
    public const int SampleRate    = 48_000;
    public const int Channels      = 2;
    public const int BitsPerSample = 16;
    public const int BytesPerFrame = Channels * BitsPerSample / 8;

    public static string FfmpegInput(string path) => $"-f s16le -ar {SampleRate} -ac {Channels} -i \"{path}\"";
}
