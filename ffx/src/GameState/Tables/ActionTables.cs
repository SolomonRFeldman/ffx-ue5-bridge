using System.Collections.Generic;

using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads FFX's commands, the monsters' own among them, and its items, which it keeps the same way.
internal static unsafe class ActionTables
{
    private static readonly CommandTable[] Commands = [CommandTable.Commands, CommandTable.Monster1, CommandTable.Monster2];

    public static List<CommandRow> ReadCommands()
    {
        var kinds = new Dictionary<int, FfxCommandKind>();
        foreach (ListedAbility ability in AbilityTable.Read()) kinds[ability.Command] = ability.Kind;

        List<CommandRow> rows = [];
        foreach (CommandTable table in Commands)
            foreach (LoadedCommand command in CommandTables.All(table))
                rows.Add(new CommandRow(
                    command.Id,
                    command.Name,
                    command.Description,
                    kinds.GetValueOrDefault(command.Id, FfxCommandKind.None),
                    command.Data->mp_cost,
                    command.Data->limit_cost,
                    EffectOf(command.Data)));
        return rows;
    }

    public static List<ItemRow> ReadItems()
    {
        List<ItemRow> rows = [];
        foreach (LoadedCommand item in CommandTables.All(CommandTable.Items))
            rows.Add(new ItemRow(item.Id, item.Name, item.Description, item.Data->is_usable_in_combat, item.Data->is_usable_outside_combat, EffectOf(item.Data)));
        return rows;
    }

    private static ActionEffect EffectOf(Command* command) => new(
        command->power,
        command->hit_count,
        FfxTerms.Elements(command->element),
        command->deals_physical_damage,
        command->deals_magical_damage,
        command->is_heal,
        command->is_cleanse,
        FfxTerms.Statuses(command->status_map, command->status_duration_map, command->flags_status_extra));
}
