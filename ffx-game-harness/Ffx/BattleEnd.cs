using System;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: How close_results ended: field (the player has control back), dropping_gear (the screen waits on which gear to
// drop from a full inventory) or no_player (the screen is closed, but no player came back: a cutscene, or game over).
public sealed record CloseResultsResult(string Outcome, int Presses, FfxSnapshot Snapshot);

// Bot: Sees a battle that is over off the screen: waits out its end, then presses Cross on each results page FFX holds.
internal sealed class BattleEnd(FfxCommands ffx)
{
    private const uint PressTicks = 3;

    // Bot: Room for the last attack, a long death animation and the victory poses.
    private const uint BattleEndWithin = 1800;

    // Bot: Room for the AP count, the gil count (some 190 ticks at most) and the slides between pages.
    private const uint NextPageWithin = 1200;

    // Bot: Room for the field to load and hand the player back.
    private const uint PlayerWithin = 300;

    // Bot: A page turned starts sliding on the tick it takes Cross.
    private const uint PageTurnsWithin = 60;

    private const int MaxPresses = 12;

    public async Task<CloseResultsResult> CloseAsync(CancellationToken ct)
    {
        FfxSnapshot now = await ffx.CurrentAsync(ct);
        if (now.Results == null)
            throw new HarnessException("this FFX's mod doesn't publish the results screen; merge main into the checkout it was built in and rebuild it");

        now = await ffx.WaitUntilAsync(s => !s.InBattle || IsFightOn(s), BattleEndWithin, "the battle's end", ct);
        if (now.InBattle)
            throw new HarnessException($"the battle isn't over: it is {now.Battle?.Acting}'s turn, and {string.Join(", ", Standing(now))} still stands");

        for (int presses = 0; ; presses++)
        {
            now = await SettledAsync(ct);
            switch (now.Results)
            {
                case ResultsScreen.DroppingGear:
                    return new CloseResultsResult("dropping_gear", presses, now);

                case ResultsScreen.Closed:
                    return new CloseResultsResult(now.Player == null ? "no_player" : "field", presses, now);
            }

            if (presses == MaxPresses) throw new HarnessException($"the results screen still waits on Cross after {MaxPresses} presses");
            await TurnPageAsync(ct);
        }
    }

    // Bot: The snapshot once the screen waits on a press or a choice, or is closed and either the player is back or
    // PlayerWithin passed without them.
    private async Task<FfxSnapshot> SettledAsync(CancellationToken ct)
    {
        uint? closedAt = null;
        return await ffx.WaitUntilAsync(s =>
        {
            if (s.Results != ResultsScreen.Closed)
            {
                closedAt = null;
                return s.Results != ResultsScreen.Animating;
            }
            closedAt ??= s.Tick;
            return s.Player != null || s.Tick - closedAt >= PlayerWithin;
        }, NextPageWithin, "the next results page", ct);
    }

    private async Task TurnPageAsync(CancellationToken ct)
    {
        await ffx.PressAsync("Cross", PressTicks, ct);
        await ffx.WaitUntilAsync(s => s.Results != ResultsScreen.Waiting, PageTurnsWithin, "the results page to turn on Cross", ct);
    }

    // Bot: A battle that is won keeps its last command list up for a while, so an open list means nothing once no enemy stands.
    private static bool IsFightOn(FfxSnapshot s) => s.MenuChoice?.Window == (int)MenuWindow.BattleCommands && Standing(s).Length > 0;

    private static string[] Standing(FfxSnapshot s)
        => (s.Battle?.Enemies ?? []).Where(enemy => enemy.Hp > 0).Select(enemy => enemy.Name).ToArray();
}
