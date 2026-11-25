using FfxUe5;

namespace FfxGameHarness;

// Bot: The command menu a party member's battle turn opens with.
internal static class BattleCommandMenu
{
    // Bot: FFX ignores presses made just after the menu opens.
    public const uint OpenSettleTicks = 30;

    public static bool IsOpen(FfxSnapshot s) => s.MenuChoice?.Window == (int)MenuWindow.BattleCommands;

    public static void Require(FfxSnapshot s, string tool)
    {
        if (!IsOpen(s))
            throw new HarnessException($"{tool} needs the battle command menu waiting on the player; menu_choice is {(s.MenuChoice is { } m ? m.Menu : "null")}");
    }
}
