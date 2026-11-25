using System.Collections.Generic;
using System.Linq;
using System.Text.Json.Serialization;

using FfxUe5;

namespace FfxGameHarness;

// Bot: A battle as agents read it: who is acting, FFX's predicted turn order, the party and enemies, and while a
// target is being picked, who is selected and everything that can be, a group's names joined by commas. Names are FFX's, with duplicate enemies numbered ("Condor 1", "Condor 2").
// An older mod publishes only acting and the party's names, and leaves the rest and Report null.
public sealed record BattleView(string? Acting, string[]? TurnOrder, Fighter[] Party, Fighter[]? Enemies, string[]? Targeting, string[]? CanTarget,
                                [property: JsonIgnore] BattleReport? Report);

// Bot: Chr is FFX's battle character slot, for tools that act on a fighter.
public sealed record Fighter(string Name, int? Hp, int? MaxHp, int? Mp, int? MaxMp, string[]? Status, [property: JsonIgnore] byte? Chr);

internal static class BattleViews
{
    // Bot: FFX predicts 32 turns; the snapshot shows the next few, which is what a decision needs.
    private const int TurnsShown = 10;

    public static BattleView From(BattleReport report)
    {
        Dictionary<byte, string> names = Names(report.Combatants);
        string NameOf(byte chr) => names.TryGetValue(chr, out string? name) ? name : $"chr {chr}";
        Fighter[] Side(bool enemies) => report.Combatants
            .Where(c => IsEnemy(c) == enemies)
            .Select(c => new Fighter(NameOf(c.Chr), c.Hp, c.MaxHp, c.Mp, c.MaxMp, c.Statuses, c.Chr))
            .ToArray();

        return new BattleView(
            report.Acting == GameHarnessLayout.NoChr ? null : NameOf(report.Acting),
            report.TurnOrder.Take(TurnsShown).Select(NameOf).ToArray(),
            Side(enemies: false),
            Side(enemies: true),
            report.Targeted()?.Select(NameOf).ToArray(),
            report.Pick is { } pick ? TargetEntries.Of(pick).Select(entry => entry.Label(NameOf)).ToArray() : null,
            report);
    }

    private static bool IsEnemy(Combatant combatant) => combatant.Chr >= GameHarnessLayout.FirstMonsterChr;

    // Bot: Each combatant's name by chr, duplicates on a side numbered in slot order.
    private static Dictionary<byte, string> Names(Combatant[] combatants)
        => combatants.GroupBy(c => (IsEnemy(c), c.Name))
                     .SelectMany(same => same.Select((c, i) => (c.Chr, Name: same.Count() > 1 ? $"{c.Name} {i + 1}" : c.Name)))
                     .ToDictionary(named => named.Chr, named => named.Name);
}
