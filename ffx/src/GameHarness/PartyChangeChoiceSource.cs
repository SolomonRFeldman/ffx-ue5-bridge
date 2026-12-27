using Fahrenheit;
using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: Reads the battle's party change list: the reserves L1 offers on a character's command list.
internal static unsafe class PartyChangeChoiceSource
{
    // Bot: DAT_0134080c, the list's length, which FUN_008a2160 wraps the cursor on.
    private const nint OffsetReserveCount = 0xF4080C;

    private const int OffsetCursor = 0x42;

    // Bot: FUN_008a87a0 ignores the pad until the window has been open this long.
    private const float TakesInputAfter = 0.3f;

    public static MenuChoice? Read()
    {
        BtlWindow* window = BattleCommandWindow.ChangingParty();
        if (window == null) return null;

        if (window->seconds_spent_in_menu < TakesInputAfter) return null;

        var names = new string[FhUtil.get_at<int>(OffsetReserveCount)];
        for (int i = 0; i < names.Length; i++)
            names[i] = FfxMenuText.Label((byte*)&Globals.Battle.player_characters[window->command_list[i]].ram.name);

        return new MenuChoice((byte)MenuWindow.BattlePartyChange, (byte)*(short*)((byte*)window + OffsetCursor), names);
    }
}
