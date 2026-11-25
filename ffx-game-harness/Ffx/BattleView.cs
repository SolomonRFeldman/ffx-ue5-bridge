using System.Collections.Generic;
using System.Linq;
using System.Text.Json.Serialization;

using FfxUe5;

namespace FfxGameHarness;

// Bot: A battle as agents read it: who is acting, FFX's predicted turn order, the party and enemies, and while a
// target is being picked, who is selected. Names are FFX's, with duplicate enemies numbered ("Condor 1", "Condor 2").
public sealed record BattleView(string? Acting, string[] TurnOrder, Fighter[] Party, Fighter[] Enemies, string[]? Targeting,
                                [property: JsonIgnore] RawBattle Raw)
{
    [JsonIgnore] public IEnumerable<Fighter> Fighters => Party.Concat(Enemies);
}

// Bot: Chr is FFX's battle character slot, for tools that act on a fighter.
public sealed record Fighter(string Name, int Hp, int MaxHp, int Mp, int MaxMp, string[] Status, [property: JsonIgnore] byte Chr);

// Bot: The battle as the mod publishes it, by battle character slot.
public sealed record RawBattle(byte Acting, byte[] TurnOrder, RawCombatant[] Combatants, uint? Targets)
{
    // Bot: The characters selected while a target is being picked, else null.
    public byte[]? Targeted
        => Targets is uint mask ? Enumerable.Range(0, 32).Where(chr => (mask & (1u << chr)) != 0).Select(chr => (byte)chr).ToArray() : null;
}

public sealed record RawCombatant(byte Chr, string Name, int Hp, int MaxHp, int Mp, int MaxMp, string[] Statuses);

internal static class BattleViews
{
    // Bot: FFX predicts 32 turns; the snapshot shows the next few, which is what a decision needs.
    private const int TurnsShown = 10;

    public static BattleView From(RawBattle raw)
    {
        Dictionary<byte, Fighter> fighters = Named(raw.Combatants).ToDictionary(f => f.Chr);
        string NameOf(byte chr) => fighters.TryGetValue(chr, out Fighter? f) ? f.Name : $"chr {chr}";

        return new BattleView(
            raw.Acting == GameHarnessLayout.NoChr ? null : NameOf(raw.Acting),
            raw.TurnOrder.Take(TurnsShown).Select(NameOf).ToArray(),
            fighters.Values.Where(f => f.Chr < GameHarnessLayout.FirstMonsterChr).ToArray(),
            fighters.Values.Where(f => f.Chr >= GameHarnessLayout.FirstMonsterChr).ToArray(),
            raw.Targeted?.Select(NameOf).ToArray(),
            raw);
    }

    private static IEnumerable<Fighter> Named(RawCombatant[] combatants)
    {
        var counts = combatants.GroupBy(c => (Enemy: c.Chr >= GameHarnessLayout.FirstMonsterChr, c.Name)).ToDictionary(g => g.Key, g => g.Count());
        var numbered = new Dictionary<(bool, string), int>();
        foreach (RawCombatant c in combatants)
        {
            var key = (c.Chr >= GameHarnessLayout.FirstMonsterChr, c.Name);
            string name = counts[key] > 1 ? $"{c.Name} {numbered[key] = numbered.GetValueOrDefault(key) + 1}" : c.Name;
            yield return new Fighter(name, c.Hp, c.MaxHp, c.Mp, c.MaxMp, c.Statuses, c.Chr);
        }
    }
}
