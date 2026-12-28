using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: Publishes the snapshot's text, target pick and results screen to ffx-game-harness: a new generation whenever any of it changes. Wire
// layout: SnapshotTextLayout.
internal sealed class SnapshotTextChannel
{
    private readonly GenerationalSection _section = new(SnapshotTextLayout.AnchorName, SnapshotTextLayout.LayoutVersion);

    private byte[] _published = [];

    public uint Session    => _section.Session;
    public uint Generation => _section.Generation;

    public void Open(FhLogger logger) => _section.Open(logger);

    public void Publish(SnapshotPayload payload)
    {
        if (!_section.IsOpen) return;

        byte[] json = payload.Encode();
        if (json.AsSpan().SequenceEqual(_published)) return;

        _published = json;
        _section.Replace(SnapshotTextLayout.OffJson + json.Length);
        _section.WriteBytes(SnapshotTextLayout.OffJsonBytes, BitConverter.GetBytes((uint)json.Length), sizeof(uint));
        _section.WriteBytes(SnapshotTextLayout.OffJson, json, json.Length);
        _section.Publish();
    }
}
