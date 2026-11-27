using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.Json;

namespace FfxUe5;

// Bot: The snapshot's text and battle, published as JSON in FFX_UE5_GameHarnessText. Compiled into both the mod and
// ffx-game-harness, so it holds no Fahrenheit types. The two are built apart: either may have fields the other lacks, so
// a field added later is nullable and null means the mod doesn't publish it.
public sealed record SnapshotPayload(string Level, string[] Options, BattleReport? Battle, ResultsScreen? Results, FrameRate? Frames)
{
    public byte[] Encode() => JsonSerializer.SerializeToUtf8Bytes(this);

    public static SnapshotPayload Decode(byte[] json) => JsonSerializer.Deserialize<SnapshotPayload>(json)!;
}

// Bot: Frames per second over the last second, and the shortest and longest time between two frames in it; the frame
// times are null while nothing draws. UE5's frame rate in harness_status takes the same shape.
public sealed record FrameRate(int Fps, float? ShortestFrameMs, float? LongestFrameMs)
{
    public static FrameRate Stopped { get; } = new(0, null, null);

    public static FrameRate Of(double fps, double shortestMs, double longestMs)
        => new((int)Math.Round(fps), (float)Math.Round(shortestMs, 1), (float)Math.Round(longestMs, 1));
}

// Bot: FFX's battle results screen: closed, counting or sliding between pages, waiting on Cross to turn the page, or on the
// list where the player drops gear from a full inventory.
public enum ResultsScreen
{
    Closed       = 0,
    Animating    = 1,
    Waiting      = 2,
    DroppingGear = 3,
}

// Bot: The character acting (NoChr while neither a command list nor target picking waits on input), FFX's predicted turn
// order, everyone in the fight, and while a target is being picked, the selection mask, a bit per chr, and what can be picked.
public sealed record BattleReport(byte Acting, byte[] TurnOrder, Combatant[] Combatants, uint? Targets, TargetPick? Pick)
{
    public IEnumerable<byte>? Targeted() => Targets is uint mask ? ChrsIn(mask) : null;

    public static IEnumerable<byte> ChrsIn(uint mask) => Enumerable.Range(0, 32).Where(chr => (mask & (1u << chr)) != 0).Select(chr => (byte)chr);
}

// Bot: The target list of each side, an entry being a mask with a bit per chr (several for a group), the cursor's index
// in its side's list, whether the command reaches both sides, and the D-pad buttons that move the cursor in this battle.
// The lists wrap.
public sealed record TargetPick(uint[] Party, uint[] Enemies, int Index, bool OnEnemies, bool ReachesBoth,
                                string Previous, string Next, string SwitchSide)
{
    public uint[] Side(bool enemies) => enemies ? Enemies : Party;
}

// Bot: A battle character in the fight or dead in it, by its battle character slot (GameHarnessLayout.FirstMonsterChr on
// are monsters).
public sealed record Combatant(byte Chr, string Name, int Hp, int MaxHp, int Mp, int MaxMp, string[] Statuses);
