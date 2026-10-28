using System;
using System.IO.MemoryMappedFiles;
using System.Text;

using FfxUe5;

using static FfxUe5.SnapshotTextLayout;

namespace FfxGameHarness;

// Bot: A snapshot's text: FFX's level name and the option labels of the choice being picked.
internal sealed record SnapshotText(string Level, string[] Options)
{
    public static SnapshotText None { get; } = new("", []);
}

// Bot: Reads FFX_UE5_GameHarnessText at the generation a snapshot names.
internal sealed class SnapshotTextReader : IDisposable
{
    private readonly GenerationalSectionReader<SnapshotText> _section = new(AnchorName, LayoutVersion, "snapshot text", Load);

    public SnapshotText? At(uint session, uint generation) => _section.At((session, generation));

    private static SnapshotText Load(MemoryMappedViewAccessor view)
    {
        int at = 0;
        string level = ReadString(view, ref at);

        var options = new string[view.ReadUInt32(at)];
        at += sizeof(uint);
        for (int i = 0; i < options.Length; i++) options[i] = ReadString(view, ref at);
        return new SnapshotText(level, options);
    }

    private static string ReadString(MemoryMappedViewAccessor view, ref int at)
    {
        var bytes = new byte[view.ReadUInt32(at)];
        view.ReadArray(at + sizeof(uint), bytes, 0, bytes.Length);
        at += sizeof(uint) + bytes.Length;
        return Encoding.UTF8.GetString(bytes);
    }

    public void Dispose() => _section.Dispose();
}
