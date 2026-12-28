using System.Collections.Generic;

using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Reads who waits on the player's choice, from the battle window that has the cursor.
internal static unsafe class ChoiceSource
{
    // Bot: Smaller entries of a list name a character or an empty place.
    private const ushort FirstCommandId = 0x2000;
    private const ushort LastCommandId  = 0x6FFF;

    private const int MonsterMaskShift = 16;

    public static ChoiceRecord Read()
    {
        BtlWindow* targeting = BattleCommandWindow.PickingTarget();
        BtlWindow* choosing  = BattleCommandWindow.HoldingInput();
        BtlWindow* waiting   = targeting != null ? targeting : choosing != null ? choosing : BattleCommandWindow.ChangingParty();

        return new ChoiceRecord(
            waiting == null ? BattleRecord.NoChr : waiting->cur_chr_id,
            choosing == null ? [] : Commands(choosing),
            targeting == null ? [] : ChrMask.List(targeting->sel_chrs | (uint)targeting->sel_mons << MonsterMaskShift));
    }

    private static List<int> Commands(BtlWindow* window)
    {
        List<int> commands = [];
        for (int entry = 0; entry < window->command_list_len; entry++)
            if (window->command_list[entry] is >= FirstCommandId and <= LastCommandId) commands.Add(window->command_list[entry]);
        return commands;
    }
}
