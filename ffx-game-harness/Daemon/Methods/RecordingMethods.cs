using System.Collections.Generic;
using System.IO;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Scenarios, traces and the checks over them, screenshots and video of FFX's and UE5's windows.
internal sealed class RecordingMethods(ScenarioRunner scenarios, RecordingService recorder, CaptureService capture,
                                       HarnessLease lease, HarnessOwnership ownership) : IMethodGroup
{
    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("run_scenario", MethodAccess.Drive,
            "Run a scenario file from the lease's checkout's ffx-game-harness/Scenarios (name or path): meet its start state, record FFX and UE5 while its steps run, check the recording. The file: { \"start\": { \"level\": \"map/bsil/bsil05\" } or { \"warp\": { \"room\": 22, \"entrance\": 1 } } (optional), \"steps\": [ { \"hold\": { \"left_y\": -1, \"ticks\": 90 } }, { \"encounters\": \"none\" }, { \"walk_to\": { \"x\": 100, \"z\": -120 } } (fails unless it ends arrived, or \"expect\": \"left_room\"), { \"take_exit\": { \"exit\": 1 } } (fails unless it ends left_room), { \"press\": \"Cross\" }, { \"wait_ticks\": 30 }, { \"warp\": { \"room\": 22, \"entrance\": 1 } } (room as snapshot's room_id), { \"wait_for_level\": { \"level\": \"map/bsil/bsil05\", \"within_ticks\": 900 } } ], \"checks\": [ \"replacements_spawned\", \"replacements_follow\" ] }. Returns the outcome, each check's first failing frame, and the report directory with the raw traces. Needs the lease.",
            [Param.Required("scenario", ParamType.String)],
            async c => await scenarios.RunAsync(Scenario.Load(ScenarioPath(c.Str("scenario"), c.Checkout)), c.Ct)),

        new("observe", MethodAccess.Open,
            "Record FFX and UE5 for a number of ticks without driving anything, then run checks over it. Works while the user plays; needs the lease unless the user holds the harness. Checks: replacements_spawned, replacements_follow.",
            [Param.Required("ticks", ParamType.Integer), Param.Required("checks", ParamType.StringList)],
            async c => await ObserveAsync(c)) { ReadOnly = true },

        new("capture", MethodAccess.Open,
            "Screenshot the FFX window and UE5's play window (or the editor window, for a session playing in a viewport) together, with FFX's tick, into ffx-game-harness/run/captures. For asking the user a visual question; don't judge the images yourself. blank=true means the window couldn't be read; not_displayed lists a game running with no window shown, as FFX runs unless started with native_display. Works while the user plays.",
            [Param.Optional("label", ParamType.String, "A few words for the capture folder name")],
            async c => await capture.CaptureAsync(c.OptStr("label"), c.Ct)) { ReadOnly = true },

        new("start_recording", MethodAccess.Drive,
            $"Start recording windows as video, with UE5's sound (every game sound plays from UE5), for showing the user something that moves, e.g. an attack: set the moment up first, then start and drive it with your usual calls. Returns once the windows' first frames are in (no_frame_yet lists any still waiting: a window that never changes sends none; not_displayed lists a game running with no window shown, as FFX runs unless started with native_display). Given seconds, it records that long (wall clock, not ticks): drive the moment, then wait_for_recording collects the clips when it ends. Without seconds it records until stop_recording, at most {RecordingService.MaxSeconds} s. stop_recording always stops it at once, so never send it in one block with the calls it should record. Needs the lease; ending the lease discards a recording still going.",
            [Param.Optional("seconds", ParamType.Integer, $"Record this long, 1 to {RecordingService.MaxSeconds}, for wait_for_recording to collect"),
             Param.Defaulted("windows", ParamType.StringList, new[] { CaptureWindows.Ue5 }, "Which windows: ue5 (UE5's play window) and/or ffx"),
             Param.Optional("label", ParamType.String, "A few words for the recording's folder name"),
             Param.Defaulted("sound", ParamType.Boolean, true, "Put UE5's sound in every clip; no_sound says why not when UE5 isn't running")],
            async c => await recorder.StartAsync(c.Holder.Client, c.OptStr("label"), c.OptInt("seconds") ?? RecordingService.MaxSeconds, c.List("windows"),
                                                 c.Bool("sound"), c.Ct)) { ReadOnly = true },

        new("stop_recording", MethodAccess.Drive,
            "Stop your recording, or collect one that stopped itself, and encode each window as an AV1 mp4 (full size, up to 60 fps, under Discord's 20 MB) into ffx-game-harness/run/captures; the user's viewer plays it. Encoding takes about as long again as the recording, per window. Frames keep the times the window showed them, so a stall is a gap between frames (ffmpeg's freezedetect or ffprobe's packet times find them), in the mp4 and in master, the full-quality recording, which the next start_recording to get a frame deletes. Each video has a frame strip (frame i at i * every_seconds) and ticks, a CSV of the FFX tick from each second into the video, good to a frame or two. frozen lists windows that never changed. sound.silent means UE5 played nothing, or was started by an older harness that left it muted while unfocused (stop_ue5 and start_ue5 again). If FFX closes mid-recording its tick stops changing in the map; if it restarts, the map ends there and ffx_tick_end is null, as it is when FFX never ticked. Call it or wait_for_recording after every start_recording.",
            [], async c => await recorder.StopAsync(c.Holder.Client, c.Ct)) { ReadOnly = true },

        // Bot: Open, so its wait doesn't take the driving turn from the calls the recording shows.
        new("wait_for_recording", MethodAccess.Open,
            "Wait for your recording to end by itself (start_recording's seconds), then collect it as stop_recording does. Call it once start_recording has returned. Never stops it early, and your other calls still run while it waits.",
            [], async c => await recorder.WaitForEndAsync(c.Client, c.Ct)) { ReadOnly = true },

        new("trim_recording", MethodAccess.Drive,
            "Cut the latest stopped recording to from..to seconds into it (read them off stop_recording's frame strips), encoding each window again from its full-quality master into a new mp4 beside it, with the whole 20 MB for that stretch. It opens on the frame showing at from and holds the one showing at to, so a window that was still in between stays a gap. Can be repeated, and also works after a stop_recording that failed, from whichever masters it made; a new start_recording discards the masters, and so does the harness daemon restarting onto a new build.",
            [Param.Required("from", ParamType.Number), Param.Required("to", ParamType.Number)],
            async c => await recorder.TrimAsync(new ClipRange(c.Double("from"), c.Double("to")), c.Ct)) { ReadOnly = true },

        new("check_recording", MethodAccess.Open,
            "Run checks over a recording already on disk (a report_directory from run_scenario or observe), e.g. after changing a check. Needs neither FFX nor the harness.",
            [Param.Required("report_directory", ParamType.String), Param.Required("checks", ParamType.StringList)],
            c => Task.FromResult<object?>(RecordingCheck.Run(c.Str("report_directory"), c.List("checks")))) { ReadOnly = true },
    ];

    private async Task<ScenarioReport> ObserveAsync(MethodCall c)
    {
        Scenario observe = Scenario.Observe(c.Count("ticks"), c.List("checks"));
        if (ownership.Evaluate().Holds) return await scenarios.RunAsync(observe, c.Ct);

        using CancellationTokenSource drive = lease.Require(c.Client, c.Ct, out _);
        return await scenarios.RunAsync(observe, c.Ct);
    }

    private static string ScenarioPath(string scenario, Checkout checkout)
    {
        string path = Path.IsPathRooted(scenario) ? scenario : Path.Combine(checkout.ScenarioDir, scenario);
        return Path.HasExtension(path) ? path : path + ".json";
    }
}
