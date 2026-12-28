using System.IO.MemoryMappedFiles;
using System.Text;

namespace FfxGameHarness;

// Bot: The snapshot text as mods published it before it was JSON, for worktrees still on one: the level and options,
// which 2 follows with text not read here.
internal static class LegacySnapshotText
{
    public static readonly uint[] Layouts = [1, 2];

    public static SnapshotText Load(MemoryMappedViewAccessor view, uint layout)
    {
        int at = 0;
        string level = ReadString(view, ref at);
        string[] options = ReadStrings(view, ref at);
        return new SnapshotText(level, options, null, null, null);
    }

    private static string[] ReadStrings(MemoryMappedViewAccessor view, ref int at)
    {
        var strings = new string[view.ReadUInt32(at)];
        at += sizeof(uint);
        for (int i = 0; i < strings.Length; i++) strings[i] = ReadString(view, ref at);
        return strings;
    }

    private static string ReadString(MemoryMappedViewAccessor view, ref int at)
    {
        var bytes = new byte[view.ReadUInt32(at)];
        view.ReadArray(at + sizeof(uint), bytes, 0, bytes.Length);
        at += sizeof(uint) + bytes.Length;
        return Encoding.UTF8.GetString(bytes);
    }
}
