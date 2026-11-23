using System;
using System.ComponentModel;
using System.Diagnostics;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Threading;
using System.Threading.Tasks;

using ModelContextProtocol;
using ModelContextProtocol.Server;

namespace FfxGameHarness;

// Bot: The agent's view of the harness. Each tool is one daemon call; failures come back as the daemon's message.
[McpServerToolType]
public sealed class HarnessTools(HarnessClient harness)
{
    private const string CheckoutDescription = "Absolute path of the checkout you build in: the game folder, or your git worktree of it";

    private static readonly TimeSpan LeasePoll = TimeSpan.FromMilliseconds(500);

    [McpServerTool(Name = "harness_status", ReadOnly = true)]
    [Description("Who holds the harness (the user, an agent's lease, or nobody), which FFX/fhstage0/UnrealEditor processes run, whose they are and, for the harness's, the checkout and content hash of the build they run, and FFX's state if it is ticking.")]
    public Task<string> Status(CancellationToken ct) => Call("status", null, ct);

    [McpServerTool(Name = "acquire_harness")]
    [Description("Take the harness lease before driving FFX (input, warp, start/stop, scenarios), for the checkout you build in: start_ffx and start_ue5 run its builds. Returns granted=false with the holder when the user or another agent has it; then work without the harness or call wait_for_harness. The lease ends on release_harness or when this session ends; after 10 minutes with no harness calls from you, another agent's acquire takes it over, and after 30 it ends by itself. Ending it stops the FFX and editor the harness started.")]
    public Task<string> Acquire([Description("What you are testing, shown to others who find the harness busy")] string reason,
                                [Description(CheckoutDescription)] string checkout, CancellationToken ct)
        => Call("acquire", new { Reason = reason, Checkout = checkout }, ct);

    [McpServerTool(Name = "wait_for_harness")]
    [Description("Block until the harness is free, then take the lease. Run it in the background and keep working.")]
    public async Task<string> WaitForHarness(string reason, [Description(CheckoutDescription)] string checkout,
                                             [Description("Give up after this many seconds")] int timeout_seconds = 600, CancellationToken ct = default)
    {
        var clock = Stopwatch.StartNew();
        while (true)
        {
            JsonNode? reply = await CallNode("acquire", new { Reason = reason, Checkout = checkout }, ct);
            if (reply?["granted"]?.GetValue<bool>() == true) return reply.ToJsonString();
            if (clock.Elapsed.TotalSeconds > timeout_seconds)
                throw new McpException($"the harness didn't free up within {timeout_seconds}s; {reply?["holder"]} has it ({reply?["reason"]})");
            await Task.Delay(LeasePoll, ct);
        }
    }

    [McpServerTool(Name = "release_harness")]
    [Description("Give the lease back when you are done with live runs. This stops the FFX and editor the harness started.")]
    public Task<string> Release(CancellationToken ct) => Call("release", null, ct);

    [McpServerTool(Name = "start_ffx")]
    [Description("Copy the lease's checkout's mod build (fahrenheit/mods/ffx-ue5/bin, built there with build.ps1) out to where FFX loads it, launch FFX through Fahrenheit and wait until the mod's game harness ticks (it boots into the intro credits). Fahrenheit's debugger stays off, since it stalls scene loads; with debugger true a crash leaves a core dump in fahrenheit/crash. FFX's own window stays hidden, as it ships, unless native_display is true; turn it on only when a check needs FFX's picture, as capture does. Needs the lease. When the harness's FFX already runs this checkout's build with the same debugger and native_display settings it is left running (already_running true); otherwise it is restarted. The reply's build is the checkout and content hash FFX runs.")]
    public Task<string> StartFfx([Description("Attach Fahrenheit's debugger to catch a crash in a core dump")] bool debugger = false,
                                 [Description("Show FFX's own window, to compare FFX's picture with UE5's")] bool native_display = false,
                                 CancellationToken ct = default)
        => Call("start_ffx", new { Debugger = debugger, NativeDisplay = native_display }, ct);

    [McpServerTool(Name = "stop_ffx", Destructive = true)]
    [Description("Kill the FFX the harness started. Never touches a game the user started. Needs the lease.")]
    public Task<string> StopFfx(CancellationToken ct) => Call("stop_ffx", null, ct);

    [McpServerTool(Name = "start_ue5")]
    [Description("Deploy the lease's checkout's UE5 plugin (ue5-plugins/FFXBridge) to the UE5 project (paths in ffx-game-harness/harness.local.json), build the editor target (clearing the deployed plugin's Intermediate first when a header or the file set changed), launch the editor straight into a play session, and wait until the plugin answers from the play world; can take many minutes. A failed build returns its errors; the full log is ffx-game-harness/run/ue5-build.log. Needs the lease. UE5 mods (plugins in the project's Mods folder) are off unless listed in mods, which enables them, and the mods they depend on, for this session's build and editor only; Mods/loadorder still ranks the enabled ones. Never turn a mod on for everyone (its .uplugin's EnabledByDefault or the .uproject). When the harness's editor is already in a play session on this checkout's plugin source with the same mods it is left running (already_running true); otherwise it is restarted. The reply's build is the checkout, content hash and mods the editor runs.")]
    public Task<string> StartUe5([Description("UE5 mods to enable, by plugin name, e.g. [\"Spells\"]")] string[]? mods = null, CancellationToken ct = default)
        => Call("start_ue5", new { Mods = mods ?? [] }, ct);

    [McpServerTool(Name = "stop_ue5", Destructive = true)]
    [Description("Kill the UE5 editor the harness started. Never touches an editor the user started. Needs the lease.")]
    public Task<string> StopUe5(CancellationToken ct) => Call("stop_ue5", null, ct);

    [McpServerTool(Name = "hand_to_user")]
    [Description("Hand the harness to the user to look at something, with the question you want them to answer: it becomes the user's claim, shown by ffx-game-harness status, so no agent drives and the harness stops nothing until you call resume_harness or they run ffx-game-harness return. Your lease stays; 30 minutes with no harness calls from you ends the hand-off and the lease, stopping the FFX and editor the harness started. Needs the lease.")]
    public Task<string> HandToUser([Description("The specific question for the user, e.g. whether Tidus's hair moves with his head")] string question, CancellationToken ct)
        => Call("hand_to_user", new { Question = question }, ct);

    [McpServerTool(Name = "resume_harness")]
    [Description("Take the harness back from the user once their answer to your hand_to_user question gives you what you need. Only ends a hand-off you made; a claim the user made themselves stays theirs.")]
    public Task<string> Resume(CancellationToken ct) => Call("resume", null, ct);

    [McpServerTool(Name = "snapshot", ReadOnly = true)]
    [Description("FFX's state now: tick, level (e.g. map/bsil/bsil05), room id, map number, story progress, event id, in_battle, scripted input ticks left, player (x, y, z in field units with y down, facing as atan2(z, x) radians, walkmesh triangle, stick_forward_yaw: the ground direction stick-up walks, from the camera), battle_state (FFX's raw Btl state byte), steer (walk_to's steering state), encounters (FFX's encounter booster: normal, tenfold or none), and menu_choice: the menu waiting on the player (menu: message, save_list, save_confirm, confirm_box, popup_list, pause_commands, battle_commands or battle_list) as a 0-based cursor into its option labels, or null. Menus with no reader also read null, though they wait on the player, such as pause submenus, shops, target picking and battle's equipment, party change, Mix, Yojimbo and results screens. Works while the user plays, if they launched FFX with FFX_UE5_GAMEHARNESS=1; without it the mod's game harness is off and FFX reads as not ticking.")]
    public Task<string> Snapshot(CancellationToken ct) => Call("snapshot", null, ct);

    [McpServerTool(Name = "hold")]
    [Description("Hold buttons and sticks for a number of game ticks (30 per second), then release; returns when done. Buttons: Square, Cross, Circle, Triangle, L1, R1, L2, R2, Select, Start, L3, R3, DPadUp, DPadRight, DPadDown, DPadLeft. Sticks are -1 to 1, 0 centred, -1 Y = pushed up. Overrides the real controller and UE5's input while held. Returns moved: how far the player walked on the ground. Prefer walk_to for getting somewhere. Needs the lease.")]
    public Task<string> Hold(int ticks, string[]? buttons = null, float left_x = 0, float left_y = 0, float right_x = 0, float right_y = 0, CancellationToken ct = default)
        => Call("hold", new { Ticks = ticks, Buttons = buttons ?? [], LeftX = left_x, LeftY = left_y, RightX = right_x, RightY = right_y }, ct);

    [McpServerTool(Name = "walk_to")]
    [Description("Walk the player to a ground point (x, z in FFX field units, as snapshot's player and the walkmesh map give them): plans a route over the room's walkmesh and steers there, re-aiming every tick. Random battles stop walks: to stay out of them, call encounters none first (FFX's F3 booster) unless the test needs battles. A point off the walkmesh snaps to the nearest walkable one (snapped_from says so). To leave the room use take_exit instead. outcome: arrived, left_room (walked into another room), battle (a battle stopped the walk: press Cross until in_battle is false, then on through the results screens, where player is null on the map level, until player is back), interrupted (a script event took the player and handed them back in this room, e.g. a story gate turning them around: that way is closed in this story state), stuck (no progress; detail says where: pick a nearer point or another route), no_player, timed_out. Needs the lease.")]
    public Task<string> WalkTo(float x, float z, [Description("Give up after this many ticks")] int max_ticks = 900,
                               [Description("End the walk when FFX changes room or level")] bool stop_on_room_change = true, CancellationToken ct = default)
        => Call("walk_to", new { X = x, Z = z, MaxTicks = max_ticks, StopOnRoomChange = stop_on_room_change }, ct);

    [McpServerTool(Name = "walkmesh", ReadOnly = true)]
    [Description("The room's walkmesh as a top-down text map to pick walk_to targets from, and its exits: '.' ground the player can walk to, ':' walkable ground they can't reach from here (another floor or a cut-off area), '#' blocked, '@' the player, '^' the way stick-up walks from there, and each exit's trigger line drawn with its mark (0-9, then A-Z). Rows are labelled with z (north up), the header with x every ten columns. exits lists them as FFX's room script holds them: index (for take_exit), mark, armed (false while the script has it switched off), leads_to (FFX room id and entrance; -1 where the script computes it, and several when it picks one by story state), line (its two ends, x and z), beyond (a point past it from where the player stands). Works while the user plays.")]
    public Task<string> Walkmesh(CancellationToken ct) => Call("walkmesh", null, ct);

    [McpServerTool(Name = "take_exit")]
    [Description("Leave the room through one of its exits (index from walkmesh's exits): walks to the exit's line over the walkmesh and straight across it, which is what makes FFX move rooms. Random battles stop it too: call encounters none first unless the test needs battles. Outcomes as walk_to; left_room is success. Needs the lease.")]
    public Task<string> TakeExit(int exit, [Description("Give up after this many ticks")] int max_ticks = 900, CancellationToken ct = default)
        => Call("take_exit", new { Exit = exit, MaxTicks = max_ticks }, ct);

    [McpServerTool(Name = "encounters")]
    [Description("Set FFX's random encounter rate with its own booster (F3 on the keyboard): none, normal or tenfold. Random battles stop walk_to and take_exit, so set none once you reach the field after starting or loading, unless the test needs battles; snapshot's encounters shows the current rate. Press-driven, so only on the field with the player in control; returns the snapshot. Needs the lease.")]
    public Task<string> Encounters(string rate, CancellationToken ct = default)
        => Call("encounters", new { Rate = rate }, ct);

    [McpServerTool(Name = "pick_menu")]
    [Description("Pick an option of the menu in snapshot's menu_choice by its label: moves the cursor there, checking each press got it closer, then presses Cross and returns the snapshot. The label matches exactly, or as part of one option; it fails, listing the options, when none or several match or no menu with a reader is waiting. Greyed-out options can't be told apart, so check the next snapshot. Needs the lease.")]
    public Task<string> PickMenu([Description("The option's label, or a part of it only that option has")] string label, CancellationToken ct = default)
        => Call("pick_menu", new { Label = label }, ct);

    [McpServerTool(Name = "press")]
    [Description("Press one button for a few ticks, then release. Needs the lease.")]
    public Task<string> Press(string button, int ticks = 3, CancellationToken ct = default)
        => Call("press", new { Button = button, Ticks = ticks }, ct);

    [McpServerTool(Name = "release_input")]
    [Description("Cancel any scripted input; the real controller and UE5 take over again. Needs the lease.")]
    public Task<string> ReleaseInput(CancellationToken ct) => Call("release_input", null, ct);

    [McpServerTool(Name = "warp")]
    [Description("Jump FFX to a room and entrance (AtelSetEventJump2). room is snapshot's room_id (not map_no), as walkmesh exits list them. Only from a loaded game, not the title screen. Follow with wait_for_level. Needs the lease.")]
    public Task<string> Warp(int room, int entrance, bool fade = true, CancellationToken ct = default)
        => Call("warp", new { Room = room, Entrance = entrance, Fade = fade }, ct);

    [McpServerTool(Name = "wait_ticks", ReadOnly = true)]
    [Description("Wait a number of FFX game ticks, then return the snapshot.")]
    public Task<string> WaitTicks(int ticks, CancellationToken ct) => Call("wait_ticks", new { Ticks = ticks }, ct);

    [McpServerTool(Name = "wait_for_level", ReadOnly = true)]
    [Description("Wait until FFX is in a level, e.g. map/bsil/bsil05; fails with where FFX is instead after within_ticks.")]
    public Task<string> WaitForLevel(string level, int within_ticks = 1800, CancellationToken ct = default)
        => Call("wait_for_level", new { Level = level, WithinTicks = within_ticks }, ct);

    [McpServerTool(Name = "run_scenario")]
    [Description("Run a scenario file from the lease's checkout's ffx-game-harness/Scenarios (name or path): meet its start state, record FFX and UE5 while its steps run, check the recording. The file: { \"start\": { \"level\": \"map/bsil/bsil05\" } or { \"warp\": { \"room\": 22, \"entrance\": 1 } } (optional), \"steps\": [ { \"hold\": { \"left_y\": -1, \"ticks\": 90 } }, { \"encounters\": \"none\" }, { \"walk_to\": { \"x\": 100, \"z\": -120 } } (fails unless it ends arrived, or \"expect\": \"left_room\"), { \"take_exit\": { \"exit\": 1 } } (fails unless it ends left_room), { \"press\": \"Cross\" }, { \"wait_ticks\": 30 }, { \"warp\": { \"room\": 22, \"entrance\": 1 } } (room as snapshot's room_id), { \"wait_for_level\": { \"level\": \"map/bsil/bsil05\", \"within_ticks\": 900 } } ], \"checks\": [ \"replacements_spawned\", \"replacements_follow\" ] }. Returns the outcome, each check's first failing frame, and the report directory with the raw traces. Needs the lease.")]
    public Task<string> RunScenario(string scenario, CancellationToken ct) => Call("run_scenario", new { Scenario = scenario }, ct);

    [McpServerTool(Name = "observe", ReadOnly = true)]
    [Description("Record FFX and UE5 for a number of ticks without driving anything, then run checks over it. Works while the user plays; needs the lease unless the user holds the harness. Checks: replacements_spawned, replacements_follow.")]
    public Task<string> Observe(int ticks, string[] checks, CancellationToken ct) => Call("observe", new { Ticks = ticks, Checks = checks }, ct);

    [McpServerTool(Name = "capture", ReadOnly = true)]
    [Description("Screenshot the FFX window and UE5's play window (or the editor window, for a session playing in a viewport) together, with FFX's tick, into ffx-game-harness/run/captures. For asking the user a visual question; don't judge the images yourself. blank=true means the window couldn't be read; not_displayed lists a game running with no window shown, as FFX runs unless started with native_display. Works while the user plays.")]
    public Task<string> Capture([Description("A few words for the capture folder name")] string? label = null, CancellationToken ct = default)
        => Call("capture", new { Label = label }, ct);

    [McpServerTool(Name = "start_recording", ReadOnly = true)]
    [Description("Start recording windows as video, for showing the user something that moves, e.g. an attack: set the moment up first, start, drive it with your usual calls, then stop_recording. Returns once the windows' first frames are in (no_frame_yet lists any still waiting: a window that never changes sends none; not_displayed lists a game running with no window shown, as FFX runs unless started with native_display). It stops itself after seconds (wall clock, not ticks) unless stop_recording comes first. Needs the lease; ending the lease discards a recording still going.")]
    public Task<string> StartRecording([Description("Stop by itself after this many seconds, 1 to 60")] int seconds = RecordingService.MaxSeconds,
                                       [Description("Which windows: ue5 (UE5's play window, the default) and/or ffx")] string[]? windows = null,
                                       [Description("A few words for the recording's folder name")] string? label = null, CancellationToken ct = default)
        => Call("start_recording", new { Seconds = seconds, Windows = windows, Label = label }, ct);

    [McpServerTool(Name = "stop_recording", ReadOnly = true)]
    [Description("Stop your recording, or collect one that stopped itself, and encode each window as an AV1 mp4 (full size, up to 60 fps, under Discord's 20 MB) into ffx-game-harness/run/captures; the user's viewer plays it. Encoding takes about as long again as the recording, per window. Frames keep the times the window showed them, so a stall is a gap between frames (ffmpeg's freezedetect or ffprobe's packet times find them), in the mp4 and in master, the full-quality recording, which the next start_recording to get a frame deletes. Each video has a frame strip (frame i at i * every_seconds) and ticks, a CSV of the FFX tick from each second into the video, good to a frame or two. frozen lists windows that never changed. If FFX closes mid-recording its tick stops changing in the map; if it restarts, the map ends there and ffx_tick_end is null, as it is when FFX never ticked. Always call it after start_recording.")]
    public Task<string> StopRecording(CancellationToken ct = default) => Call("stop_recording", null, ct);

    [McpServerTool(Name = "trim_recording", ReadOnly = true)]
    [Description("Cut the latest stopped recording to from..to seconds into it (read them off stop_recording's frame strips), encoding each window again from its full-quality master into a new mp4 beside it, with the whole 20 MB for that stretch. It opens on the frame showing at from and holds the one showing at to, so a window that was still in between stays a gap. Can be repeated, and also works after a stop_recording that failed, from whichever masters it made; a new start_recording discards the masters.")]
    public Task<string> TrimRecording(double from, double to, CancellationToken ct = default) => Call("trim_recording", new { From = from, To = to }, ct);

    [McpServerTool(Name = "check_recording", ReadOnly = true)]
    [Description("Run checks over a recording already on disk (a report_directory from run_scenario or observe), e.g. after changing a check. Needs neither FFX nor the harness.")]
    public string CheckRecording(string report_directory, string[] checks)
    {
        try
        {
            return JsonSerializer.Serialize(RecordingCheck.Run(report_directory, checks), HarnessProtocol.Json);
        }
        catch (HarnessException ex)
        {
            throw new McpException(ex.Message);
        }
    }

    private async Task<string> Call(string method, object? parameters, CancellationToken ct)
        => (await CallNode(method, parameters, ct))?.ToJsonString() ?? "null";

    private async Task<JsonNode?> CallNode(string method, object? parameters, CancellationToken ct)
    {
        try
        {
            return await harness.CallAsync(method, parameters, ct);
        }
        catch (HarnessException ex)
        {
            throw new McpException(ex.Message);
        }
    }
}
