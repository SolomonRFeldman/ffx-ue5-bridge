using System;
using System.Numerics;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

public sealed record PadSticks(float LeftX = 0, float LeftY = 0, float RightX = 0, float RightY = 0);

// Bot: A hold's end state, with how far the player walked on the ground during it (null without a player).
public sealed record HoldResult(float? Moved, FfxSnapshot Snapshot);

// Bot: The game-facing verbs, in game ticks: snapshot, waits, scripted input and warps.
internal sealed class FfxCommands(GameHarnessClient driver)
{
    // Bot: Ticks a booster press gets to show: one pad poll, and polls pause during map loads.
    private const uint BoosterSettleTicks = 30;

    public FfxSnapshot LastSnapshot() => driver.Read();

    public async Task<FfxSnapshot> CurrentAsync(CancellationToken ct)
    {
        await driver.RequireTickingAsync(ct);
        return driver.Read();
    }

    public Task<bool> IsTickingAsync(CancellationToken ct) => driver.IsTickingAsync(TimeSpan.FromMilliseconds(500), ct);

    public async Task<FfxSnapshot> HoldAsync(string[] buttons, PadSticks sticks, uint ticks, CancellationToken ct)
    {
        uint[] args = HoldArgs(buttons, sticks, ticks);
        uint pollsBefore = driver.Read().ScriptedPadPolls;
        uint shownAt = await driver.SendAsync(GameHarnessCommand.Hold, args, ct);
        FfxSnapshot done = await driver.WaitUntilAsync(s => s.Tick >= shownAt && s.ScriptedInputTicksLeft == 0,
                                                       ticks + GameHarnessClient.SlackTicks, "the scripted input to finish", ct);

        // Bot: The trailing neutral tick is one of the polls, so a hold FFX saw at all reaches at least two.
        uint polls = done.ScriptedPadPolls - pollsBefore;
        if (polls < 2)
            throw new HarnessException($"the {ticks}-tick hold reached {polls} pad polls, so FFX never saw it: FFX polled its pad less often than once in {ticks} ticks");
        return done;
    }

    public async Task<HoldResult> HoldMeasuredAsync(string[] buttons, PadSticks sticks, uint ticks, CancellationToken ct)
    {
        PlayerState? before = driver.Read().Player;
        FfxSnapshot after = await HoldAsync(buttons, sticks, ticks, ct);
        float? moved = before is null || after.Player is null
            ? null
            : MathF.Round(Vector2.Distance(new Vector2(before.X, before.Z), new Vector2(after.Player.X, after.Player.Z)), 1);
        return new HoldResult(moved, after);
    }

    public Task<FfxSnapshot> PressAsync(string button, uint ticks, CancellationToken ct)
        => HoldAsync([button], new PadSticks(), ticks, ct);

    public Task AbandonInputAsync() => driver.AbandonInputAsync();

    public async Task<FfxSnapshot> ReleaseInputAsync(CancellationToken ct)
    {
        uint shownAt = await driver.SendAsync(GameHarnessCommand.ReleaseInput, [], ct);
        return await driver.WaitUntilAsync(s => s.Tick >= shownAt && s.ScriptedInputTicksLeft == 0, 30, "input release", ct);
    }

    // Bot: The booster cycles normal -> tenfold -> none, so at most one press per rate.
    public async Task<FfxSnapshot> SetEncountersAsync(string rate, CancellationToken ct)
    {
        string wanted = EncounterRates.Parse(rate);
        FfxSnapshot now = await CurrentAsync(ct);
        for (int press = 0; press < EncounterRates.Count && now.Encounters != wanted; press++)
        {
            string before = now.Encounters;
            uint shownAt = await driver.SendAsync(GameHarnessCommand.Booster, [(uint)GameHarnessBooster.EncounterRate], ct);
            now = await driver.WaitUntilAsync(s => s.Tick >= shownAt + BoosterSettleTicks || s.Encounters != before,
                                              BoosterSettleTicks + GameHarnessClient.SlackTicks, "the encounter booster", ct);
            if (now.Encounters == before)
                throw new HarnessException($"FFX ignored the encounter booster (still {before}); it only toggles on the field with the player in control");
        }
        return now;
    }

    public async Task<FfxSnapshot> WarpAsync(int room, int entrance, bool fade, CancellationToken ct)
    {
        uint shownAt = await driver.SendAsync(GameHarnessCommand.Warp, [(uint)room, (uint)entrance, fade ? 1u : 0u], ct);
        return await driver.WaitUntilAsync(s => s.Tick >= shownAt, 30, "the warp command", ct);
    }

    public async Task<FfxSnapshot> SetScriptVariableAsync(ScriptVariableWrite write, CancellationToken ct)
    {
        uint shownAt = await driver.SendAsync(GameHarnessCommand.SetSaveVar, [(uint)write.Offset, (uint)write.Width, write.Value], ct);
        return await driver.WaitUntilAsync(s => s.Tick >= shownAt, 30, "the save variable write", ct);
    }

    public async Task<FfxSnapshot> QueueBattleAsync(uint encounter, uint transition, CancellationToken ct)
    {
        uint shownAt = await driver.SendAsync(GameHarnessCommand.StartBattle, [encounter, transition], ct);
        return await driver.WaitUntilAsync(s => s.Tick >= shownAt, 30, "the battle request", ct);
    }

    public async Task<FfxSnapshot> SetBattleDebugAsync(int flag, bool on, CancellationToken ct)
    {
        uint shownAt = await driver.SendAsync(GameHarnessCommand.BattleDebug, [(uint)flag, on ? 1u : 0u], ct);
        return await driver.WaitUntilAsync(s => s.Tick >= shownAt, 30, "the battle debug flag", ct);
    }

    public Task<uint> LoadSaveAsync(int slot, CancellationToken ct)
        => driver.SendAsync(GameHarnessCommand.LoadSave, [(uint)slot], ct);

    public Task<uint> WriteRoomStateAsync(uint[] packedRoom, CancellationToken ct)
        => driver.SendAsync(GameHarnessCommand.WriteRoomState, packedRoom, ct);

    public async Task<FfxSnapshot> WaitTicksAsync(uint ticks, CancellationToken ct)
    {
        uint until = driver.Tick + ticks;
        return await driver.WaitUntilAsync(s => s.Tick >= until, ticks + 1, $"{ticks} ticks", ct);
    }

    public Task<FfxSnapshot> WaitUntilAsync(Func<FfxSnapshot, bool> done, uint withinTicks, string what, CancellationToken ct)
        => driver.WaitUntilAsync(done, withinTicks, what, ct);

    public Task<FfxSnapshot> WaitForPlayerGoneAsync(uint withinTicks, CancellationToken ct)
        => driver.WaitUntilAsync(s => s.Player == null, withinTicks, "the player to leave for the warp", ct);

    public Task<FfxSnapshot> WaitForRoomAsync(int room, uint withinTicks, CancellationToken ct)
        => driver.WaitUntilAsync(s => s.RoomId == room && s.Player != null, withinTicks, $"room {room} with the player in it", ct);

    public Task<FfxSnapshot> WaitForLevelAsync(string level, uint withinTicks, CancellationToken ct)
        => driver.WaitUntilAsync(s => s.Level == level.Trim('/'), withinTicks, $"level '{level}'", ct);

    // Bot: The Hold command's arguments; throws for no ticks, an unknown button or a stick outside -1 to 1.
    public static uint[] HoldArgs(string[] buttons, PadSticks sticks, uint ticks)
    {
        if (ticks == 0) throw new HarnessException("a hold or press needs at least 1 tick");
        uint mask = 0;
        foreach (string button in buttons)
        {
            int bit = Array.FindIndex(GameHarnessLayout.ButtonNames, n => n.Equals(button, StringComparison.OrdinalIgnoreCase));
            if (bit < 0) throw new HarnessException($"unknown button '{button}'; buttons are {string.Join(", ", GameHarnessLayout.ButtonNames)}");
            mask |= 1u << bit;
        }
        return [mask, ticks, Axis(sticks.LeftX, "left_x"), Axis(sticks.LeftY, "left_y"), Axis(sticks.RightX, "right_x"), Axis(sticks.RightY, "right_y")];
    }

    private static uint Axis(float value, string name)
    {
        if (value is not (>= -1f and <= 1f)) throw new HarnessException($"{name} is {value}; sticks run -1 to 1 with 0 centred");
        return BitConverter.SingleToUInt32Bits(value);
    }
}
