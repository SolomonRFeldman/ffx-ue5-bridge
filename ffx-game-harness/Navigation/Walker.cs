using System;
using System.Collections.Generic;
using System.Numerics;
using System.Threading;
using System.Threading.Tasks;

using FfxUe5;

namespace FfxGameHarness;

// Bot: How a walk ended: arrived, left_room (crossed into another room or level), battle, interrupted (a script event
// took the player and gave them back in the same room), stuck, no_player, timed_out.
public sealed record WalkResult(string Outcome, string Detail, uint Ticks, float[] Target, float[]? SnappedFrom,
                                int Corners, float DistanceLeft, FfxSnapshot Snapshot);

// Bot: walk_to and take_exit: plans over the room's walkmesh, then has the mod steer the player through the path's
// corners one at a time, watching every tick for arrival, a room change, a battle, or a stall.
internal sealed class Walker(GameHarnessClient driver, WalkmeshReader walkmesh, ExitsReader exits)
{
    // Bot: Field units. The mod stops within 4 of the last corner; earlier corners hand over sooner so the walk flows.
    private const float CornerHandover = 10.0f;

    // Bot: Ticks to keep watching after arriving: a walk ending on an exit's trigger moves rooms a moment later.
    private const uint SettleTicks = 15;

    // Bot: FFX switches the room id first and the level name up to a fade later.
    private const uint LevelNameLagTicks = 300;

    private const uint  StallTicks    = 45;
    private const float StallProgress = 3.0f;

    private const uint PlayerGoneTicks = 600;

    // Bot: Field units past an exit's line take_exit aims for, so the crossing happens mid-stride.
    public const float ExitOvershoot = 20.0f;

    public Task<WalkResult> WalkToAsync(float x, float z, uint maxTicks, bool stopOnRoomChange, CancellationToken ct)
        => WalkAsync(new Vector2(x, z), null, maxTicks, stopOnRoomChange, ct);

    // Bot: FFX's trigger fires on the crossing, so the walk carries on past the line.
    public async Task<WalkResult> TakeExitAsync(int index, uint maxTicks, CancellationToken ct)
    {
        RoomExit exit = exits.Get(index);
        if (!exit.Armed) throw new HarnessException($"exit {index} is switched off by the room's script right now");
        PlayerState player = RequirePlayer(driver.Read());
        return await WalkAsync(exit.Middle, exit.Beyond(new Vector2(player.X, player.Z), ExitOvershoot), maxTicks, true, ct);
    }

    private async Task<WalkResult> WalkAsync(Vector2 requested, Vector2? through, uint maxTicks, bool stopOnRoomChange, CancellationToken ct)
    {
        await driver.RequireTickingAsync(ct);
        FfxSnapshot start = driver.Read();
        if (start.InBattle) throw new HarnessException("FFX is in a battle; walk_to works on the field");
        PlayerState player = RequirePlayer(start);

        Walkmesh mesh = walkmesh.Current();
        var from = new Vector2(player.X, player.Z);
        if (player.Triangle < 0) throw new HarnessException($"the player at ({player.X}, {player.Z}) isn't on the walkmesh");
        bool[] reachable = mesh.ReachableFrom(player.Triangle);

        int toTriangle = mesh.Locate(requested, reachable);
        Vector2 target = requested;
        if (toTriangle < 0) (toTriangle, target) = mesh.Nearest(requested, reachable);
        float[]? snappedFrom = target == requested ? null : [requested.X, requested.Y];

        List<Vector2> corners = WalkPlanner.Plan(mesh, player.Triangle, from, toTriangle, target);
        if (through is Vector2 past) corners.Add(past);
        if (corners.Count == 0)
            return new WalkResult("arrived", "the player already stands there", 0, [MathF.Round(target.X, 1), MathF.Round(target.Y, 1)],
                                  snappedFrom, 0, 0, start);
        Vector2 last = corners[^1];
        float[] targetOut = [MathF.Round(last.X, 1), MathF.Round(last.Y, 1)];

        int corner = 0;
        uint shownAt = await Steer(corners[0], maxTicks, ct);
        uint lastTick = start.Tick;
        (float Left, uint Tick) best = (RouteLeft(from, corners, 0), start.Tick);
        float lastLeft = best.Left;

        while (true)
        {
            FfxSnapshot now = await driver.WaitUntilAsync(s => s.Tick != lastTick, 90, "the next tick", ct);
            lastTick = now.Tick;
            uint ticks = now.Tick - start.Tick;

            if (stopOnRoomChange && LeftRoom(now))
                return await Stop("left_room", "", now, lastLeft);
            if (now.InBattle)
                return await Stop("battle", BattleDetail(now), now, lastLeft);
            if (now.Player is not PlayerState at)
                return await PlayerGone(now, lastLeft);

            var position = new Vector2(at.X, at.Z);
            float left = lastLeft = RouteLeft(position, corners, corner);
            if (ticks >= maxTicks)
                return await Stop("timed_out", $"not there after {maxTicks} ticks", now, left);

            if (now.Tick >= shownAt)
            {
                if (corner == corners.Count - 1 && now.Steer == nameof(SteerState.Arrived))
                    return await Settle(now, ticks);
                if (now.Steer is nameof(SteerState.TimedOut) or nameof(SteerState.NoPlayer) or nameof(SteerState.NoCamera))
                    return await Stop("stuck", $"the mod's steering ended with {now.Steer}", now, left);
            }

            if (corner < corners.Count - 1 && Vector2.Distance(position, corners[corner]) <= CornerHandover)
            {
                corner++;
                shownAt = await Steer(corners[corner], maxTicks - ticks, ct);
            }

            if (left < best.Left - StallProgress) best = (left, now.Tick);
            else if (now.Tick - best.Tick >= StallTicks)
                return await Stop("stuck", $"no progress for {StallTicks} ticks at ({at.X}, {at.Z}), triangle {at.Triangle}, heading for corner {corner + 1} of {corners.Count} at ({corners[corner].X:0.0}, {corners[corner].Y:0.0})", now, left);
        }

        Task<uint> Steer(Vector2 point, uint ticks, CancellationToken token)
            => driver.SendAsync(GameHarnessCommand.Steer, [BitConverter.SingleToUInt32Bits(point.X), BitConverter.SingleToUInt32Bits(point.Y), ticks], token);

        async Task<FfxSnapshot> AwaitLevelName(FfxSnapshot moved)
            => moved.Level != start.Level
                ? moved
                : await driver.WaitUntilAsync(s => s.Level != start.Level, LevelNameLagTicks, "the new room's level name", ct);

        bool LeftRoom(FfxSnapshot now) => now.Level != start.Level || now.RoomId != start.RoomId;

        async Task<WalkResult> Settle(FfxSnapshot arrived, uint ticks)
        {
            FfxSnapshot now = await driver.WaitUntilAsync(s => s.Tick >= arrived.Tick + SettleTicks || LeftRoom(s), SettleTicks + GameHarnessClient.SlackTicks, "the walk to settle", ct);
            if (!LeftRoom(now)) return Result("arrived", $"reached the target in {ticks} ticks", now, 0);

            now = await AwaitLevelName(now);
            return Result("left_room", $"reached the target in {ticks} ticks, which crossed into {now.Level}, room {now.RoomId}", now, 0);
        }

        // Bot: FFX drops the player actor for room transitions, battles, and script events that take control.
        async Task<WalkResult> PlayerGone(FfxSnapshot gone, float left)
        {
            await driver.SendAsync(GameHarnessCommand.ReleaseInput, [], ct);
            FfxSnapshot now = await driver.WaitUntilAsync(s => s.Player != null || s.InBattle || LeftRoom(s) || s.Tick >= gone.Tick + PlayerGoneTicks,
                                                          PlayerGoneTicks + GameHarnessClient.SlackTicks, "the player to come back", ct);
            if (LeftRoom(now))
            {
                now = await AwaitLevelName(now);
                return Result("left_room", $"now in {now.Level}, room {now.RoomId}", now, left);
            }
            if (now.InBattle) return Result("battle", BattleDetail(now), now, left);
            if (now.Player is PlayerState back)
                return Result("interrupted", $"a script event took the player for {now.Tick - gone.Tick} ticks and gave them back at ({back.X}, {back.Z}): the room's script stopped the walk (a story gate, or a scene)", now, left);
            return Result("no_player", $"the player actor has been gone for {PlayerGoneTicks} ticks: a cutscene, or a message waiting for Cross", now, left);
        }

        async Task<WalkResult> Stop(string outcome, string detail, FfxSnapshot now, float left)
        {
            await driver.SendAsync(GameHarnessCommand.ReleaseInput, [], ct);
            if (outcome != "left_room") return Result(outcome, detail, now, left);

            now = await AwaitLevelName(now);
            return Result(outcome, $"now in {now.Level}, room {now.RoomId}", now, left);
        }

        WalkResult Result(string outcome, string detail, FfxSnapshot now, float left)
            => new(outcome, detail, now.Tick - start.Tick, targetOut, snappedFrom, corners.Count, MathF.Round(left, 1), now);
    }

    private static string BattleDetail(FfxSnapshot battle)
        => battle.Encounters == "none"
            ? "a scripted battle started (random encounters are already off)"
            : $"a battle started with random encounters {battle.Encounters}: once back on the field, call encounters \"none\" (FFX's F3 booster) unless the test needs battles";

    private static PlayerState RequirePlayer(FfxSnapshot snapshot)
        => snapshot.Player ?? throw new HarnessException("FFX has no player actor (title screen, battle, or cutscene)");

    private static float RouteLeft(Vector2 position, List<Vector2> corners, int corner)
    {
        float left = Vector2.Distance(position, corners[corner]);
        for (int i = corner; i + 1 < corners.Count; i++) left += Vector2.Distance(corners[i], corners[i + 1]);
        return left;
    }
}
