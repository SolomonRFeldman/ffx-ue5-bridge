using System.IO.MemoryMappedFiles;
using System.Linq;
using System.Text;

namespace FfxGameHarness;

// Bot: The snapshot text as mods published it before it was JSON, for worktrees still on one: 1 has the level and options,
// 2 adds who acts and the party's names.
internal static class LegacySnapshotText
{
    public static readonly uint[] Layouts = [1, 2];

    public static SnapshotText Load(MemoryMappedViewAccessor view, uint layout)
    {
        int at = 0;
        string level = ReadString(view, ref at);
        string[] options = ReadStrings(view, ref at);
        return new SnapshotText(level, options, layout >= 2 ? ReadBattle(view, ref at) : null, null, null);
    }

    private static BattleView? ReadBattle(MemoryMappedViewAccessor view, ref int at)
    {
        if (!ReadFlag(view, ref at)) return null;

        string? acting = ReadFlag(view, ref at) ? ReadString(view, ref at) : null;
        Fighter[] party = ReadStrings(view, ref at).Select(name => new Fighter(name, null, null, null, null, null, null)).ToArray();
        return new BattleView(acting, null, party, null, null, null, null);
    }

    private static string[] ReadStrings(MemoryMappedViewAccessor view, ref int at)
    {
        var strings = new string[view.ReadUInt32(at)];
        at += sizeof(uint);
        for (int i = 0; i < strings.Length; i++) strings[i] = ReadString(view, ref at);
        return strings;
    }

    private static bool ReadFlag(MemoryMappedViewAccessor view, ref int at) => view.ReadByte(at++) != 0;

    private static string ReadString(MemoryMappedViewAccessor view, ref int at)
    {
        var bytes = new byte[view.ReadUInt32(at)];
        view.ReadArray(at + sizeof(uint), bytes, 0, bytes.Length);
        at += sizeof(uint) + bytes.Length;
        return Encoding.UTF8.GetString(bytes);
    }
}
