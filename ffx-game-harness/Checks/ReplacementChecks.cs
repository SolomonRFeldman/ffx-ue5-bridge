using System;
using System.Collections.Generic;
using System.Linq;

namespace FfxGameHarness;

public sealed record CheckResult(string Name, string Status, int FramesChecked, int Failures, string? FirstFailure, string? Note = null);

// Bot: Invariants of actor replacement, FFX as the oracle. Each runs over a recorded run and reports its first
// failing frame. A check with nothing to check is skipped, never passed.
internal static class ReplacementChecks
{
    private const double FollowToleranceCm      = 1.0;
    private const double FollowToleranceDegrees = 1.0;

    private static readonly IReadOnlyDictionary<string, Func<RunTrace, Tally>> Checks = new Dictionary<string, Func<RunTrace, Tally>>
    {
        ["replacements_spawned"] = ReplacementsSpawned,
        ["replacements_follow"]  = ReplacementsFollow,
    };

    public static void Require(string name)
    {
        if (!Checks.ContainsKey(name))
            throw new HarnessException($"unknown check '{name}'; checks are {string.Join(", ", Checks.Keys)}");
    }

    public static CheckResult Run(string name, RunTrace trace)
    {
        Require(name);
        if (!trace.Ue5Traced)
            return new CheckResult(name, "skipped", 0, 0, null, "no UE5 trace: no play session answered, or UE5 didn't confirm closing it");

        return Checks[name](trace).Result(name);
    }

    // Bot: A Replaced By actor that destroyed itself reads as missing.
    private static Tally ReplacementsSpawned(RunTrace trace)
    {
        var tally = new Tally("no actor of a replaced model appeared");

        foreach (Ue5Frame frame in trace.Ue5Frames)
        {
            foreach (Ue5ListedSlot slot in frame.Listed)
            {
                int spawned = slot.Spawned.Length;
                tally.Add(frame.Tick, spawned >= slot.ReplacedBy ? null
                    : $"slot {slot.Slot} ({ModelPaths.Describe(slot.Model)}) has {spawned} of {slot.ReplacedBy} Replaced By actors");
            }
        }
        return tally;
    }

    private static Tally ReplacementsFollow(RunTrace trace)
    {
        var tally = new Tally("no live replacement had a placement");

        foreach (Ue5Frame frame in trace.Ue5Frames)
        {
            foreach (Ue5ListedSlot slot in frame.Listed.Where(s => s.Placement.Result == "found"))
            {
                foreach (Ue5Spawned actor in slot.Spawned)
                {
                    double distance = Distance(actor.Loc, slot.Placement.Loc!);
                    double angle    = AngleDegrees(actor.Rot, slot.Placement.Rot!);
                    tally.Add(frame.Tick, distance <= FollowToleranceCm && angle <= FollowToleranceDegrees ? null
                        : $"{actor.Class} on slot {slot.Slot} ({ModelPaths.Describe(slot.Model)}) is {distance:0.##} cm and {angle:0.##} deg off its placement");
                }
            }
        }
        return tally;
    }

    private static double Distance(double[] a, double[] b)
        => Math.Sqrt(a.Zip(b, (x, y) => (x - y) * (x - y)).Sum());

    private static double AngleDegrees(double[] a, double[] b)
    {
        double dot = Math.Min(1.0, Math.Abs(a.Zip(b, (x, y) => x * y).Sum()));
        return 2.0 * Math.Acos(dot) * 180.0 / Math.PI;
    }

    private sealed class Tally(string nothingToCheck)
    {
        private int     _checked;
        private int     _failures;
        private string? _first;

        public void Add(long tick, string? failure)
        {
            _checked++;
            if (failure == null) return;
            _failures++;
            _first ??= $"tick {tick}: {failure}";
        }

        public CheckResult Result(string name)
        {
            if (_checked == 0) return new CheckResult(name, "skipped", 0, 0, null, nothingToCheck);
            return new CheckResult(name, _failures == 0 ? "pass" : "fail", _checked, _failures, _first);
        }
    }
}
