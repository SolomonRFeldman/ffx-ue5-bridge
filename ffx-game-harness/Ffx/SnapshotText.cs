using System;
using System.IO.MemoryMappedFiles;
using System.Text;

using FfxUe5;

using static FfxUe5.SnapshotTextLayout;

namespace FfxGameHarness;

// Bot: A snapshot's text: FFX's level name, the option labels of the choice being picked, and the battle.
internal sealed record SnapshotText(string Level, string[] Options, BattleView? Battle)
{
    public static SnapshotText None { get; } = new("", [], null);
}

// Bot: Reads FFX_UE5_GameHarnessText at the generation a snapshot names.
internal sealed class SnapshotTextReader : IDisposable
{
    private readonly GenerationalSectionReader<SnapshotText> _section = new(AnchorName, LayoutVersion, "snapshot text", Load);

    public bool IsLive => _section.IsLive;

    public SnapshotText? At(uint session, uint generation) => _section.At((session, generation));

    private static SnapshotText Load(MemoryMappedViewAccessor view)
    {
        int at = 0;
        string level = ReadString(view, ref at);

        var options = new string[view.ReadUInt32(at)];
        at += sizeof(uint);
        for (int i = 0; i < options.Length; i++) options[i] = ReadString(view, ref at);
        return new SnapshotText(level, options, ReadBattle(view, ref at));
    }

    private static BattleView? ReadBattle(MemoryMappedViewAccessor view, ref int at)
    {
        if (!ReadFlag(view, ref at)) return null;

        byte acting = view.ReadByte(at++);
        var turns = new byte[view.ReadByte(at++)];
        view.ReadArray(at, turns, 0, turns.Length);
        at += turns.Length;

        var combatants = new RawCombatant[view.ReadByte(at++)];
        for (int i = 0; i < combatants.Length; i++) combatants[i] = ReadCombatant(view, ref at);

        uint? targets = null;
        if (ReadFlag(view, ref at))
        {
            targets = view.ReadUInt32(at);
            at += sizeof(uint);
        }
        return BattleViews.From(new RawBattle(acting, turns, combatants, targets));
    }

    private static RawCombatant ReadCombatant(MemoryMappedViewAccessor view, ref int at)
    {
        byte chr = view.ReadByte(at++);
        string name = ReadString(view, ref at);
        int hp = ReadInt(view, ref at), maxHp = ReadInt(view, ref at), mp = ReadInt(view, ref at), maxMp = ReadInt(view, ref at);
        var statuses = new string[view.ReadByte(at++)];
        for (int i = 0; i < statuses.Length; i++) statuses[i] = ReadString(view, ref at);
        return new RawCombatant(chr, name, hp, maxHp, mp, maxMp, statuses);
    }

    private static int ReadInt(MemoryMappedViewAccessor view, ref int at)
    {
        int value = view.ReadInt32(at);
        at += sizeof(int);
        return value;
    }

    private static bool ReadFlag(MemoryMappedViewAccessor view, ref int at) => view.ReadByte(at++) != 0;

    private static string ReadString(MemoryMappedViewAccessor view, ref int at)
    {
        var bytes = new byte[view.ReadUInt32(at)];
        view.ReadArray(at + sizeof(uint), bytes, 0, bytes.Length);
        at += sizeof(uint) + bytes.Length;
        return Encoding.UTF8.GetString(bytes);
    }

    public void Dispose() => _section.Dispose();
}
