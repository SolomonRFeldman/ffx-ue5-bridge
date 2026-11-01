using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

public sealed record ScenarioReport(string Scenario, string Outcome, string? StepFailure, IReadOnlyList<HarnessProcess> Processes,
                                    FfxSnapshot? End, RecordingSummary Recording, IReadOnlyList<CheckResult> Checks);

// Bot: Runs a scenario: meets its start state, records both sides while its steps run, then checks the recording
// and writes report.json beside it, with the processes and builds it ran on.
internal sealed class ScenarioRunner(FfxCommands ffx, Walker walker, SessionRecorder recorder, HarnessOwnership ownership,
                                     HarnessPaths paths, DaemonLog log)
{
    public const string ReportFile = "report.json";

    // Bot: The plugin traces to one file at a time, so recordings don't overlap.
    private readonly SemaphoreSlim _recording = new(1, 1);

    public async Task<ScenarioReport> RunAsync(Scenario scenario, CancellationToken ct)
    {
        if (!await _recording.WaitAsync(0, ct)) throw new HarnessException("another scenario or observe is recording; try again when it ends");
        try
        {
            return await RunExclusiveAsync(scenario, ct);
        }
        finally
        {
            _recording.Release();
        }
    }

    private async Task<ScenarioReport> RunExclusiveAsync(Scenario scenario, CancellationToken ct)
    {
        await ffx.CurrentAsync(ct);
        foreach (string check in scenario.Checks) ReplacementChecks.Require(check);
        IReadOnlyList<HarnessProcess> processes = ownership.Survey();

        await MeetStartAsync(scenario, ct);

        string directory = Path.Combine(paths.ReportDir, $"{scenario.Name}-{DateTime.UtcNow:yyyyMMdd-HHmmss-fff}");
        ActiveRecording recording = await recorder.StartAsync(directory);

        string? stepFailure;
        RecordingSummary summary;
        try
        {
            stepFailure = await RunStepsAsync(scenario, ct);
        }
        finally
        {
            summary = await recording.StopAsync();
        }
        if (summary.Failure is { } failure) stepFailure ??= $"recording FFX failed: {failure}";

        RunTrace trace = RunTrace.Load(summary.Directory, summary.Ue5Traced);
        var checks = scenario.Checks.Select(c => ReplacementChecks.Run(c, trace)).ToList();

        string outcome = stepFailure != null           ? "step_failed"
                       : checks.Any(c => c.Status == "fail") ? "fail"
                       : checks.All(c => c.Status == "pass") ? "pass"
                       : "incomplete";

        // Bot: Written even if the call is cancelled now: the run is over.
        var report = new ScenarioReport(scenario.Name, outcome, stepFailure, processes, EndSnapshot(scenario, stepFailure), summary, checks);
        await File.WriteAllTextAsync(Path.Combine(directory, ReportFile),
                                     JsonSerializer.Serialize(report, new JsonSerializerOptions(HarnessProtocol.Json) { WriteIndented = true }),
                                     CancellationToken.None);
        return report;
    }

    // Bot: Null when a step failed and FFX can't be read either.
    private FfxSnapshot? EndSnapshot(Scenario scenario, string? stepFailure)
    {
        try
        {
            return ffx.LastSnapshot();
        }
        catch (HarnessException ex) when (stepFailure != null)
        {
            log.Error($"{scenario.Name}: no end snapshot after its failed step: {ex.Message}");
            return null;
        }
    }

    // Bot: The first step's failure, or null once every step ran.
    private async Task<string?> RunStepsAsync(Scenario scenario, CancellationToken ct)
    {
        for (int i = 0; i < scenario.Steps.Count; i++)
        {
            try
            {
                await RunStepAsync(scenario.Steps[i], ct);
            }
            catch (HarnessException ex)
            {
                await ffx.AbandonInputAsync();
                return $"step {i + 1} {scenario.Steps[i].ToJsonString()}: {ex.Message}";
            }
        }
        return null;
    }

    private async Task MeetStartAsync(Scenario scenario, CancellationToken ct)
    {
        if (scenario.StartWarp is { } warp)
        {
            await ffx.WarpAsync(warp.Room, warp.Entrance, fade: false, ct);
            // Bot: FFX drops the player while the jump loads, which tells the landing apart from already being there.
            await ffx.WaitForPlayerGoneAsync(150, ct);
            if (scenario.StartLevel != null) await ffx.WaitForLevelAsync(scenario.StartLevel, 1800, ct);
            await ffx.WaitForRoomAsync(warp.Room, 1800, ct);
            return;
        }

        string level = ffx.LastSnapshot().Level;
        if (scenario.StartLevel != null && level != scenario.StartLevel.Trim('/'))
            throw new HarnessException($"{scenario.Name} starts in '{scenario.StartLevel}', but FFX is in '{level}'");
    }

    private Task RunStepAsync(JsonObject step, CancellationToken ct)
    {
        (string kind, JsonNode? value) = step.First();
        JsonObject? args = value as JsonObject;

        return kind switch
        {
            "hold"           => ffx.HoldAsync(HarnessParams.StrArray(args, "buttons"), HarnessParams.Sticks(args), HarnessParams.UInt(args, "ticks"), ct),
            "press"          => ffx.PressAsync(value is JsonValue ? HarnessParams.Value<string>(value, kind) : HarnessParams.Str(args, "button"),
                                               HarnessParams.UInt(args, "ticks", 3), ct),
            "wait_ticks"     => ffx.WaitTicksAsync(HarnessParams.UInt(step, kind), ct),
            "warp"           => ffx.WarpAsync(HarnessParams.Int(args, "room"), HarnessParams.Int(args, "entrance"), HarnessParams.Bool(args, "fade", true), ct),
            "wait_for_level" => ffx.WaitForLevelAsync(HarnessParams.Str(args, "level"), HarnessParams.UInt(args, "within_ticks", 1800), ct),
            "walk_to"        => WalkStepAsync(args, ct),
            "take_exit"      => TakeExitStepAsync(args, ct),
            "encounters"     => ffx.SetEncountersAsync(HarnessParams.Value<string>(value, kind), ct),
            _                => throw new HarnessException($"unknown step '{kind}'; steps are hold, press, wait_ticks, warp, wait_for_level, walk_to, take_exit, encounters"),
        };
    }

    // Bot: Fails the step unless the walk ends as expected ("arrived" unless the step says e.g. "left_room").
    private async Task WalkStepAsync(JsonObject? args, CancellationToken ct)
    {
        string expect = HarnessParams.OptStr(args, "expect") ?? "arrived";
        WalkResult walk = await walker.WalkToAsync(HarnessParams.Float(args, "x"), HarnessParams.Float(args, "z"),
                                                   HarnessParams.UInt(args, "max_ticks", 900), stopOnRoomChange: true, ct);
        if (walk.Outcome != expect) throw new HarnessException($"walk_to ended {walk.Outcome}, expected {expect}: {walk.Detail}");
    }

    private async Task TakeExitStepAsync(JsonObject? args, CancellationToken ct)
    {
        WalkResult walk = await walker.TakeExitAsync(HarnessParams.Int(args, "exit"), HarnessParams.UInt(args, "max_ticks", 900), ct);
        if (walk.Outcome != "left_room") throw new HarnessException($"take_exit ended {walk.Outcome}: {walk.Detail}");
    }
}
