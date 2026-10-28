using System;
using System.Collections.Generic;
using System.IO;
using System.Numerics;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the room's exits to ffx-game-harness: a new generation whenever one appears, moves, or is armed or disarmed.
// Wire layout: ExitsLayout.
internal sealed class ExitsChannel
{
    private readonly GenerationalSection _section = new(ExitsLayout.AnchorName, ExitsLayout.LayoutVersion);

    private byte[] _published = [];

    public void Open(FhLogger logger) => _section.Open(logger);

    public void Publish()
    {
        if (!_section.IsOpen) return;

        byte[] encoded = Encode(ExitTriggerSource.Read());
        if (encoded.AsSpan().SequenceEqual(_published)) return;

        _published = encoded;
        _section.Replace(encoded.Length);
        _section.WriteBytes(0, encoded, encoded.Length);
        _section.Publish();
    }

    private static byte[] Encode(List<ExitTrigger> exits)
    {
        using var stream = new MemoryStream();
        using var writer = new BinaryWriter(stream);

        writer.Write((uint)exits.Count);
        foreach (ExitTrigger exit in exits)
        {
            writer.Write(exit.Worker);
            writer.Write((byte)(exit.Armed ? 1 : 0));
            writer.Write((byte)exit.Destinations.Count);
            Write(writer, exit.Start);
            Write(writer, exit.End);
            foreach (ExitDestination destination in exit.Destinations)
            {
                writer.Write(destination.Room);
                writer.Write(destination.Entrance);
            }
        }
        writer.Flush();
        return stream.ToArray();
    }

    private static void Write(BinaryWriter writer, Vector3 point)
    {
        writer.Write(point.X);
        writer.Write(point.Y);
        writer.Write(point.Z);
    }
}
