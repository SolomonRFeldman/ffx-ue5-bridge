using System;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: How pass_turn ended: arrived (the character's command list is open) or battle_over.
public sealed record PassTurnResult(string Outcome, int Passed, FfxSnapshot Snapshot);

// Bot: Passes battle turns with Triangle on the command menu until a party member's turn. FFX ignores a press made just
// after the menu opens, acts on a later one 6 to 40 ticks on (measured), then closes the menu for about 2 ticks and
// opens it for the next character. When a battle ends (passing lets enemies attack, and counterattacks can kill the
// last of them) the menu stays up and ignores Triangle until the raw battle state moves off its value, some 200 ticks on.
internal sealed class BattleTurns(FfxCommands ffx)
{
    private const uint PressTicks      = 3;
    private const uint OpenSettleTicks = 30;

    // Bot: Room for enemy turns and their animations, should they come before the next party member's, or a battle's end.
    private const uint NextTurnWithin = 1800;

    private const int MaxPasses = 8;

    public async Task<PassTurnResult> PassToAsync(string character, CancellationToken ct)
    {
        FfxSnapshot now = await ffx.CurrentAsync(ct);
        string wanted = PartyMember(now, character);
        if (!Named(now.Battle?.Acting, wanted))
        {
            RequireCommandMenu(now);
            now = await SettleAsync(ct);
        }

        for (int passed = 0; ; passed++)
        {
            if (!now.InBattle) return new PassTurnResult("battle_over", passed, now);
            if (Named(now.Battle?.Acting, wanted)) return new PassTurnResult("arrived", passed, now);
            if (passed == MaxPasses) throw new HarnessException($"{wanted}'s turn didn't come in {MaxPasses} passes; it is {now.Battle?.Acting ?? "nobody"}'s");

            RequireCommandMenu(now);
            now = await PassOneAsync(ct);
        }
    }

    private static string PartyMember(FfxSnapshot now, string character)
    {
        if (!now.InBattle) throw new HarnessException("pass_turn needs a battle; in_battle is false");
        if (now.Battle is not { } battle) throw new HarnessException("this FFX's mod doesn't publish the battle; merge main into the checkout it was built in and rebuild it");
        return battle.Party.Select(member => member.Name).FirstOrDefault(name => Named(name, character))
            ?? throw new HarnessException($"no party member in the battle is named '{character}'; the party is {string.Join(", ", battle.Party.Select(m => m.Name))}");
    }

    private static bool Named(string? name, string wanted) => string.Equals(name, wanted, StringComparison.OrdinalIgnoreCase);

    // Bot: Returns once the next character's command menu takes input, so the caller's next press isn't ignored.
    private async Task<FfxSnapshot> PassOneAsync(CancellationToken ct)
    {
        int inputState = ffx.LastSnapshot().BattleState;
        await ffx.PressAsync("Triangle", PressTicks, ct);
        FfxSnapshot closed = await ffx.WaitUntilAsync(s => !s.InBattle || !IsCommandMenu(s) || s.BattleState != inputState,
                                                      NextTurnWithin, "the command menu to close on Triangle", ct);
        if (!closed.InBattle) return closed;
        FfxSnapshot reopened = await ffx.WaitUntilAsync(s => !s.InBattle || (IsCommandMenu(s) && s.BattleState == inputState),
                                                        NextTurnWithin, "the next turn's command menu or the battle's end", ct);
        return reopened.InBattle ? await SettleAsync(ct) : reopened;
    }

    private async Task<FfxSnapshot> SettleAsync(CancellationToken ct)
    {
        FfxSnapshot settled = await ffx.WaitTicksAsync(OpenSettleTicks, ct);
        if (settled.InBattle) RequireCommandMenu(settled);
        return settled;
    }

    private static bool IsCommandMenu(FfxSnapshot s) => s.MenuChoice?.Window == (int)MenuWindow.BattleCommands;

    private static void RequireCommandMenu(FfxSnapshot s)
    {
        if (!IsCommandMenu(s))
            throw new HarnessException($"pass_turn needs the battle command menu waiting on the player; menu_choice is {(s.MenuChoice is { } m ? m.Menu : "null")}");
    }
}
