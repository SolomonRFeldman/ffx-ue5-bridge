using System;
using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Names the attacks a monster's battle script uses that land its hit. A command with no spell file (both
// animation ids 0) plays as its user's motion, whose hit frame (FUN_007b7680) starts the user's hit effect on each
// target; one with a spell file plays its magic DLL instead. Monster commands are kernel monmagic1 (ids 0x4000 +
// index) and monmagic2 (0x6000 + index), which FUN_00781d40 loads into the two pointers MsGetComData reads.
internal static unsafe class MonsterAttacks
{
    private static readonly (int Kind, nint TableRva)[] CommandTables = [(0x4, 0xD2A930), (0x6, 0xD2A934)];
    private const int  KindShift   = 12;
    private const int  IndexMask   = 0xFFF;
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
        if (!IsMonsterCommand(commandId)) return null;

        byte* textBase = null;
        Command* command = FfxCall.MsGetComData.fnptr!(commandId, &textBase);
        if (command == null || textBase == null) throw new InvalidOperationException($"FFX has no data for monster command 0x{commandId:X4}");
        bool landsHit = command->anim_1 == NoSpellFile && command->anim_2 == NoSpellFile && (command->flags_damage & DealsDamage) != 0;
        return landsHit ? FfxMenuText.Label(textBase + command->name.standard.text_offset) : null;
    }

    private static bool IsMonsterCommand(int commandId)
    {
        foreach ((int kind, nint tableRva) in CommandTables)
        {
            if (commandId >> KindShift != kind) continue;

            byte* table = (byte*)FhUtil.get_at<nint>(tableRva);
            if (table == null) throw new InvalidOperationException($"FFX has not loaded its monster commands at 0x{tableRva:X}");
            int index = commandId & IndexMask;
            foreach (ExcelHeader header in ExcelHeaders.Of(table))
                if (index >= header.index_first && index <= header.index_last) return true;
            return false;
        }
        return false;
    }
}
