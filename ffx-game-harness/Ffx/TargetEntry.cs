using System;
using System.Collections.Generic;
using System.Linq;

using FfxUe5;

namespace FfxGameHarness;

// Bot: One choice in target picking: a fighter or a group, at its index in its side's list.
internal sealed record TargetEntry(bool OnEnemies, int Index, byte[] Chrs)
{
    public string Label(Func<byte, string> nameOf) => string.Join(", ", Chrs.Select(nameOf));
}

internal static class TargetEntries
{
    // Bot: The choices the cursor can reach, its own side's first.
    public static IEnumerable<TargetEntry> Of(TargetPick pick)
        => pick.ReachesBoth ? Side(pick, pick.OnEnemies).Concat(Side(pick, !pick.OnEnemies)) : Side(pick, pick.OnEnemies);

    private static IEnumerable<TargetEntry> Side(TargetPick pick, bool enemies)
        => pick.Side(enemies).Select((mask, index) => new TargetEntry(enemies, index, BattleReport.ChrsIn(mask).ToArray()));
}
