using System;
using System.IO;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the snapshot's text to ffx-game-harness, the level name and the choice's option labels: a new generation
// whenever either changes. Wire layout: SnapshotTextLayout.
internal sealed class SnapshotTextChannel
{
    private readonly GenerationalSection _section = new(SnapshotTextLayout.AnchorName, SnapshotTextLayout.LayoutVersion);

    private byte[] _published = [];

    public uint Session    => _section.Session;
    public uint Generation => _section.Generation;

    public void Open(FhLogger logger) => _section.Open(logger);

    public void Publish(string levelName, string[] options)
    {
        if (!_section.IsOpen) return;

        byte[] encoded = Encode(levelName, options);
        if (encoded.AsSpan().SequenceEqual(_published)) return;

        _published = encoded;
        _section.Replace(encoded.Length);
        _section.WriteBytes(0, encoded, encoded.Length);
        _section.Publish();
    }

    private static byte[] Encode(string levelName, string[] options)
    {
        using var stream = new MemoryStream();
        using var writer = new BinaryWriter(stream);

        Write(writer, levelName);
        writer.Write((uint)options.Length);
        foreach (string option in options) Write(writer, option);
        writer.Flush();
        return stream.ToArray();
    }

    private static void Write(BinaryWriter writer, string text)
    {
        byte[] bytes = Encoding.UTF8.GetBytes(text);
        writer.Write((uint)bytes.Length);
        writer.Write(bytes);
    }
}
