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

    public void Publish(string levelName, string[] options, BattleReport? battle)
    {
        if (!_section.IsOpen) return;

        byte[] encoded = Encode(levelName, options, battle);
        if (encoded.AsSpan().SequenceEqual(_published)) return;

        _published = encoded;
        _section.Replace(encoded.Length);
        _section.WriteBytes(0, encoded, encoded.Length);
        _section.Publish();
    }

    private static byte[] Encode(string levelName, string[] options, BattleReport? battle)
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

    private static void WriteBattle(BinaryWriter writer, BattleReport? battle)
    {
        writer.Write(battle is null ? (byte)0 : (byte)1);
        if (battle is not BattleReport report) return;

        writer.Write(report.Acting);
        writer.Write((byte)report.TurnOrder.Length);
        writer.Write(report.TurnOrder);
        writer.Write((byte)report.Combatants.Length);
        foreach (Combatant combatant in report.Combatants) WriteCombatant(writer, combatant);
        writer.Write(report.Targets is null ? (byte)0 : (byte)1);
        if (report.Targets is uint targets) writer.Write(targets);
    }

    private static void WriteCombatant(BinaryWriter writer, Combatant combatant)
    {
        writer.Write(combatant.Chr);
        Write(writer, combatant.Name);
        writer.Write(combatant.Hp);
        writer.Write(combatant.MaxHp);
        writer.Write(combatant.Mp);
        writer.Write(combatant.MaxMp);
        writer.Write((byte)combatant.Statuses.Length);
        foreach (string status in combatant.Statuses) Write(writer, status);
    }

    private static void Write(BinaryWriter writer, string text)
    {
        byte[] bytes = Encoding.UTF8.GetBytes(text);
        writer.Write((uint)bytes.Length);
        writer.Write(bytes);
    }
}
