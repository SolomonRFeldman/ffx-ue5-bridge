using System;
using System.Collections.Generic;
using System.Linq;

using FfxUe5;

namespace FfxGameHarness;

// Bot: The character acting (NoChr while neither a command list nor target picking waits on input), FFX's predicted turn
// order, everyone in the fight, and while a target is being picked, the selection mask, a bit per chr, and what can be picked.
public sealed record BattleReport(byte Acting, byte[] TurnOrder, Combatant[] Combatants, uint? Targets, TargetPick? Pick)
{
    public IEnumerable<byte>? Targeted() => Targets is uint mask ? ChrsIn(mask) : null;

    public static IEnumerable<byte> ChrsIn(uint mask) => Enumerable.Range(0, 32).Where(chr => (mask & (1u << chr)) != 0).Select(chr => (byte)chr);
}

// Bot: A battle character in the fight or dead in it, by its battle character slot (GameHarnessLayout.FirstMonsterChr on
// are monsters).
public sealed record Combatant(byte Chr, string Name, int Hp, int MaxHp, int Mp, int MaxMp, string[] Statuses);

// Bot: Reads the battle FFX sends UE5's battle subsystem.
internal sealed class BattleReportReader
{
    private readonly ChannelStateReader<BattleRecord, object>     _battle     = new("ffx.battle", "battle", record => record);
    private readonly ChannelStateReader<CombatantsRecord, object> _combatants = new("ffx.battle.combatants", "combatants", record => record);
    private readonly ChannelStateReader<ChoiceRecord, object>     _choice     = new("ffx.battle.choice", "choice in battle", record => record);

    // Bot: Pick is what the snapshot says can be picked, null while no target is.
    public BattleReport Read(TargetPick? pick)
    {
        var battle     = (BattleRecord)Sent(_battle.TryGet());
        var combatants = (CombatantsRecord)Sent(_combatants.TryGet());
        var choice     = (ChoiceRecord)Sent(_choice.TryGet());
        return new BattleReport(
            choice.Chooser == BattleRecord.NoChr ? GameHarnessLayout.NoChr : (byte)choice.Chooser,
            [.. battle.TurnOrder.Select(chr => (byte)chr)],
            [.. combatants.Combatants.Where(combatant => combatant.InFight).Select(CombatantOf)],
            pick is null ? null : choice.Targets.Aggregate(0u, (mask, chr) => mask | 1u << chr),
            pick);
    }

    private static object Sent(object? record) => record ?? throw new HarnessException("FFX has sent no battle yet");

    private static Combatant CombatantOf(CombatantRecord record)
        => new((byte)record.Chr, record.Name, record.Hp, record.MaxHp, record.Mp, record.MaxMp,
               [.. record.Statuses.Select(status => status.Status.ToString().ToLowerInvariant())]);
}
