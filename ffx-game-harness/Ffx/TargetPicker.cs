using System;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: Picks a battle target by name: moves the cursor there, checking where each press took it, then presses Cross.
internal sealed class TargetPicker(FfxCommands ffx)
{
    private const uint PressTicks      = 3;
    private const uint MoveSettleTicks = 15;
    private const uint ConfirmWithin   = 30;

    // Bot: Both sides' lists at their longest, and a side switch.
    private const int MaxPresses = 30;

    public async Task<FfxSnapshot> PickAsync(string name, bool confirm, CancellationToken ct)
    {
        FfxSnapshot now = await ffx.CurrentAsync(ct);
        TargetPick pick = RequirePick(now);
        TargetEntry wanted = Find(now.Battle!, pick, name);

        for (int presses = 0; pick.OnEnemies != wanted.OnEnemies || pick.Index != wanted.Index; presses++)
        {
            if (presses == MaxPresses) throw new HarnessException($"the target cursor didn't reach {name} in {MaxPresses} presses");
            now = await StepAsync(pick, wanted, ct);
            pick = RequirePick(now);
        }
        if (!confirm) return now;

        await ffx.PressAsync("Cross", PressTicks, ct);
        return await ffx.WaitUntilAsync(s => s.Battle?.Report?.Pick == null, ConfirmWithin, $"FFX to take {name} as the target", ct);
    }

    private static TargetPick RequirePick(FfxSnapshot now)
    {
        if (now.Battle?.Report is { Pick: { } pick }) return pick;
        if (now.Battle is { Report: null } or { Report.Targets: not null })
            throw new HarnessException("this FFX's mod doesn't publish what can be targeted; merge main into the checkout it was built in and rebuild it");
        throw new HarnessException("no target is being picked; choose a command that needs one first (pick_menu)");
    }

    private static TargetEntry Find(BattleView battle, TargetPick pick, string name)
        => TargetEntries.Of(pick).FirstOrDefault(entry => entry.Chrs.Any(chr => chr == ChrNamed(battle, name)))
            ?? throw new HarnessException($"'{name}' can't be targeted; the choices are {string.Join(", ", battle.CanTarget!.Select(c => $"'{c}'"))}");

    private static byte? ChrNamed(BattleView battle, string name)
        => battle.Party.Concat(battle.Enemies!).FirstOrDefault(f => f.Name.Equals(name, StringComparison.OrdinalIgnoreCase))?.Chr;

    // Bot: Switching sides lands on whoever FFX finds nearest by angle and distance, so only the side is sure.
    private async Task<FfxSnapshot> StepAsync(TargetPick from, TargetEntry wanted, CancellationToken ct)
    {
        bool switching = from.OnEnemies != wanted.OnEnemies;
        int count = from.Side(from.OnEnemies).Length;
        int ahead = (wanted.Index - from.Index + count) % count;
        bool forward = ahead <= count - ahead;
        string button = switching ? from.SwitchSide : forward ? from.Next : from.Previous;
        int landing = (from.Index + (forward ? 1 : count - 1)) % count;

        await ffx.PressAsync(button, PressTicks, ct);
        return await ffx.WaitUntilAsync(
            s => s.Battle?.Report?.Pick is { } pick && (switching ? pick.OnEnemies == wanted.OnEnemies : pick.OnEnemies == from.OnEnemies && pick.Index == landing),
            MoveSettleTicks, $"the target cursor to move on {button}", ct);
    }
}
