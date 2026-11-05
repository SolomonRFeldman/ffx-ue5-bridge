using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: Picks a menu option by its label: steps the cursor there, checking each press got it closer, then presses Cross.
internal sealed class MenuPicker(FfxCommands ffx)
{
    private const uint PressTicks      = 3;
    private const uint MoveSettleTicks = 15;
    private const int  BattleGridColumns = 2;

    public async Task<FfxSnapshot> PickAsync(string label, CancellationToken ct)
    {
        FfxSnapshot now = await ffx.CurrentAsync(ct);
        MenuChoice menu = now.MenuChoice ?? throw new HarnessException($"no menu with a reader is waiting on the player in level '{now.Level}'");
        int target = FindOption(menu, label);

        while (menu.Cursor != target) menu = await StepAsync(menu, target, ct);
        return await ffx.PressAsync("Cross", PressTicks, ct);
    }

    private static int FindOption(MenuChoice menu, string label)
    {
        int[] exact = Matching(menu, option => option.Equals(label, StringComparison.OrdinalIgnoreCase));
        int[] found = exact.Length > 0 ? exact : Matching(menu, option => option.Contains(label, StringComparison.OrdinalIgnoreCase));
        if (found.Length == 1) return found[0];

        if (found.Length == 0) throw new HarnessException($"menu {menu.Menu} has no option matching '{label}'; its options are {Quoted(menu.Options)}");
        throw new HarnessException($"menu {menu.Menu} has {found.Length} options matching '{label}': {Quoted(found.Select(i => menu.Options[i]))}");
    }

    private static string Quoted(IEnumerable<string> options) => string.Join(", ", options.Select(o => $"'{o}'"));

    private static int[] Matching(MenuChoice menu, Func<string, bool> matches)
        => menu.Options.Select((option, index) => (option, index)).Where(o => matches(o.option)).Select(o => o.index).ToArray();

    private async Task<MenuChoice> StepAsync(MenuChoice menu, int target, CancellationToken ct)
    {
        int columns = Columns(menu);
        string button = ButtonTowards(menu.Cursor, target, columns);
        await ffx.PressAsync(button, PressTicks, ct);

        FfxSnapshot after = await ffx.WaitUntilAsync(s => s.MenuChoice?.Window != menu.Window || s.MenuChoice.Cursor != menu.Cursor,
                                                     MoveSettleTicks, $"menu {menu.Menu}'s cursor to move on {button}", ct);
        if (after.MenuChoice is not { } moved || moved.Window != menu.Window)
            throw new HarnessException($"menu {menu.Menu} closed while moving its cursor to '{menu.Options[target]}'");
        if (Distance(moved.Cursor, target, columns).CompareTo(Distance(menu.Cursor, target, columns)) >= 0)
            throw new HarnessException($"{button} moved menu {menu.Menu}'s cursor from {menu.Cursor} to {moved.Cursor}, no closer to {target}");
        return moved;
    }

    // Bot: Lists that run sideways are one row of all their options.
    private static int Columns(MenuChoice menu) => (MenuWindow)menu.Window switch
    {
        MenuWindow.SaveConfirm or MenuWindow.TkList => menu.Options.Length,
        MenuWindow.BattleGrid                       => BattleGridColumns,
        _                                           => 1,
    };

    private static string ButtonTowards(int cursor, int target, int columns)
    {
        if (cursor / columns != target / columns) return target > cursor ? "DPadDown" : "DPadUp";
        return target > cursor ? "DPadRight" : "DPadLeft";
    }

    private static (int Rows, int Columns) Distance(int cursor, int target, int columns)
        => (Math.Abs(cursor / columns - target / columns), Math.Abs(cursor % columns - target % columns));
}
