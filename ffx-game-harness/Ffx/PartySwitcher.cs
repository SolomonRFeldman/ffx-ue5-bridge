using System;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: Switches a reserve in for the party member whose turn it is, seeing the newcomer's command menu up.
internal sealed class PartySwitcher(FfxCommands ffx)
{
    private const uint PressTicks = 3;

    // Bot: The list takes input 0.3 s after L1 opens it.
    private const uint ListOpensWithin = 20;

    // Bot: FFX closes the list on the tick it takes a choice, and keeps it up when it refuses one.
    private const uint ChoiceTakenWithin = 10;

    // Bot: The swap's animation runs 49 to 81 ticks (measured).
    private const uint NewcomerWithin = 600;

    public async Task<FfxSnapshot> SwitchInAsync(string name, CancellationToken ct)
    {
        FfxSnapshot now = await ffx.CurrentAsync(ct);
        if (!now.InBattle) throw new HarnessException("switch_member needs a battle; in_battle is false");
        if (now.Battle?.Party.Any(member => Named(member.Name, name)) == true) throw new HarnessException($"{name} is already fighting");

        MenuChoice list = IsPartyList(now) ? now.MenuChoice! : await OpenListAsync(now, ct);
        string? reserve = list.Options.FirstOrDefault(option => Named(option, name));
        if (reserve == null) throw await BackOutAsync($"'{name}' isn't a reserve; they are {string.Join(", ", list.Options)}", ct);

        await new MenuPicker(ffx).PickAsync(reserve, ct);
        FfxSnapshot picked = await ffx.WaitTicksAsync(ChoiceTakenWithin, ct);
        if (IsPartyList(picked)) throw await BackOutAsync($"FFX refused to switch {reserve} in: a KO'd reserve can't fight", ct);

        FfxSnapshot arrived = await ffx.WaitUntilAsync(s => !s.InBattle || (BattleCommandMenu.IsOpen(s) && Named(s.Battle?.Acting, reserve)),
                                                       NewcomerWithin, $"{reserve}'s command menu", ct);
        if (!arrived.InBattle) throw new HarnessException($"the battle ended before {reserve}'s command menu opened");
        return await ffx.WaitTicksAsync(BattleCommandMenu.OpenSettleTicks, ct);
    }

    private async Task<MenuChoice> OpenListAsync(FfxSnapshot now, CancellationToken ct)
    {
        BattleCommandMenu.Require(now, "switch_member");
        await ffx.WaitTicksAsync(BattleCommandMenu.OpenSettleTicks, ct);
        await ffx.PressAsync("L1", PressTicks, ct);
        FfxSnapshot opened = await ffx.WaitTicksAsync(ListOpensWithin, ct);
        if (!IsPartyList(opened))
            throw new HarnessException($"L1 didn't open the list of reserves: FFX doesn't let {now.Battle?.Acting} switch here, or this FFX's mod doesn't read that list (merge main into the checkout it was built in and rebuild it)");
        return opened.MenuChoice!;
    }

    private async Task<HarnessException> BackOutAsync(string why, CancellationToken ct)
    {
        await ffx.PressAsync("Circle", PressTicks, ct);
        return new HarnessException(why);
    }

    private static bool IsPartyList(FfxSnapshot s) => s.MenuChoice?.Window == (int)MenuWindow.BattlePartyChange;

    private static bool Named(string? name, string wanted) => string.Equals(name, wanted, StringComparison.OrdinalIgnoreCase);
}
