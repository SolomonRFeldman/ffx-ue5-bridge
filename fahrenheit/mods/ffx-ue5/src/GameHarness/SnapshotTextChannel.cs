using System;
using System.IO;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the snapshot's text to ffx-game-harness, the level name, the choice's option labels and the battle's
// turn: a new generation whenever any changes. Wire layout: SnapshotTextLayout.
internal sealed class SnapshotTextChannel
{
    private readonly GenerationalSection _section = new(SnapshotTextLayout.AnchorName, SnapshotTextLayout.LayoutVersion);

    private byte[] _published = [];

    public uint Session    => _section.Session;
    public uint Generation => _section.Generation;

    public void Open(FhLogger logger) => _section.Open(logger);

    public void Publish(string levelName, string[] options, BattleTurn? battle)
    {
        if (!_section.IsOpen) return;

        byte[] encoded = Encode(levelName, options, battle);
        if (encoded.AsSpan().SequenceEqual(_published)) return;

        _published = encoded;
        _section.Replace(encoded.Length);
        _section.WriteBytes(0, encoded, encoded.Length);
        _section.Publish();
    }

    private static byte[] Encode(string levelName, string[] options, BattleTurn? battle)
    {
        using var stream = new MemoryStream();
        using var writer = new BinaryWriter(stream);

        Write(writer, levelName);
        writer.Write((uint)options.Length);
        foreach (string option in options) Write(writer, option);
        WriteBattle(writer, battle);
        writer.Flush();
        return stream.ToArray();
    }

    private static void WriteBattle(BinaryWriter writer, BattleTurn? battle)
    {
        writer.Write(battle is null ? (byte)0 : (byte)1);
        if (battle is not BattleTurn turn) return;

        writer.Write(turn.Acting is null ? (byte)0 : (byte)1);
        if (turn.Acting is not null) Write(writer, turn.Acting);
        writer.Write((uint)turn.Frontline.Length);
        foreach (string name in turn.Frontline) Write(writer, name);
    }

    private static void Write(BinaryWriter writer, string text)
    {
        byte[] bytes = Encoding.UTF8.GetBytes(text);
        writer.Write((uint)bytes.Length);
        writer.Write(bytes);
    }
}
