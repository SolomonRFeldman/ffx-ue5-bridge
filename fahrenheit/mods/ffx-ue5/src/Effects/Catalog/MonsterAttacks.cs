using System;
using System.Collections.Generic;
using System.Linq;

namespace FfxUe5;

// Bot: Names the attacks a monster's battle script uses that land its hit. A command with no spell file (both
// animation ids 0) plays as its user's motion, whose hit frame (FUN_007b7680) starts the user's hit effect on each
// target; one with a spell file plays its magic DLL instead. Monster commands are kernel monmagic1 and monmagic2.
internal static unsafe class MonsterAttacks
{
    private const int  NoSpellFile = 0;
    // Bot: Command.flags_damage bits 0 and 1: physical and magical damage.
    private const byte DealsDamage = 0b11;

    public static SortedSet<string> LandingHit(IEnumerable<AtelEffectCall> scriptCalls)
    {
        var attacks = new SortedSet<string>(StringComparer.Ordinal);
        foreach (AtelEffectCall call in scriptCalls)
        {
            if (call.Kind == AtelEffectCallKind.UseCommand && call.Args[^1] is int commandId && NameIfLandsHit(commandId) is string name)
                attacks.Add(name);
        }
        return attacks;
    }

    private static string? NameIfLandsHit(int commandId)
    {
        CommandTable? table = CommandTable.OfMonsters.FirstOrDefault(t => CommandTables.Contains(t, commandId));
        if (table == null) return null;

        LoadedCommand command = CommandTables.Read(table, commandId);
        bool landsHit = command.Data->anim_1 == NoSpellFile && command.Data->anim_2 == NoSpellFile && (command.Data->flags_damage & DealsDamage) != 0;
        return landsHit ? command.Name : null;
    }
}
