using System.IO;

namespace FfxUe5;

// Bot: Flat little-endian binary payload ('FXMC' v2) read by the plugin's FFFXMotionClip: model id, global
// motion id of the first sequence that plays the clip (-1 if none), clip index, record length, then the
// clip record's raw bytes exactly as FFX holds them.
internal static class MotionClipWriter
{
    private const uint Magic   = 0x434D5846; // 'FXMC'
    private const uint Version = 2;

    public static void Write(string outputPath, short modelId, int globalMotionId, MotionClip clip)
    {
        string? directory = Path.GetDirectoryName(outputPath);
        if (!string.IsNullOrEmpty(directory)) Directory.CreateDirectory(directory);

        using FileStream   stream = File.Create(outputPath);
        using BinaryWriter writer = new(stream);

        writer.Write(Magic);
        writer.Write(Version);
        writer.Write((int)modelId);
        writer.Write(globalMotionId);
        writer.Write(clip.Index);
        writer.Write(clip.Bytes.Length);
        writer.Write(clip.Bytes);
    }
}
