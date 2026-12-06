using System.Collections.Generic;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Starting and stopping the FFX and UE5 editor the harness runs, on the lease's checkout's builds, and loading
// FFX into a save.
internal sealed class RunnerMethods(FfxLauncher ffx, Ue5Launcher ue5, SaveLoader saves) : IMethodGroup
{
    public IEnumerable<HarnessMethod> Methods() =>
    [
        new("start_ffx", MethodAccess.Drive,
            "Build the lease's checkout's mod in Release (replacing a build.ps1 -Debug build) into its fahrenheit/mods/ffx-ue5/bin (a failed build returns its errors; the full log is ffx-game-harness/run/mod-build.log), copy it out to where FFX loads it, launch FFX through Fahrenheit and wait until it has loaded. With its window hidden, FFX then holds at its first frame (held_at_boot true) until a UE5 play session starts or a harness call needs it running (input, waits, snapshot, walking), so it never plays its intro unwatched: start it while the editor compiles and every run starts from the same frame. With native_display it boots straight into the intro credits. Fahrenheit's debugger stays off, since it stalls scene loads; with debugger true a crash leaves a core dump in fahrenheit/crash. FFX's own window stays hidden, as it ships, unless native_display is true; turn it on only when a check needs FFX's picture, as capture does. Needs the lease. When the harness's FFX already runs this checkout's build with the same debugger and native_display settings it is left running (already_running true); otherwise it is restarted. The reply's build is the checkout and content hash FFX runs.",
            [Param.Defaulted("debugger", ParamType.Boolean, false, "Attach Fahrenheit's debugger to catch a crash in a core dump"),
             Param.Defaulted("native_display", ParamType.Boolean, false, "Show FFX's own window, to compare FFX's picture with UE5's")],
            async c => await ffx.StartAsync(c.Checkout, c.Bool("debugger"), c.Bool("native_display"), c.Ct)),

        new("stop_ffx", MethodAccess.Drive,
            "Kill the FFX the harness started. Never touches a game the user started. Needs the lease.",
            [], c => Task.FromResult<object?>(new { Stopped = ffx.Stop() })) { Destructive = true },

        new("load_save", MethodAccess.Drive,
            "Put FFX on the field of a save with no menus, from any state: builds the checkout's mod in Release as start_ffx does (a failed build returns its errors and leaves FFX as it was), starts FFX if it isn't running, restarts it if a game is loaded or the build changed (keeping its debugger and native_display settings), skips the intro credits and loads the save from Fahrenheit's active save set into its room. Returns the snapshot once the player is on the field. The auto saves are copied aside first and put back when FFX exits, so nothing played after it stays in them. Needs the lease.",
            [Param.Defaulted("save", ParamType.String, "Autosave", "\"Autosave\" or a save slot number")],
            async c => await saves.LoadAsync(c.Checkout, c.Str("save"), c.Ct)) { Destructive = true },

        new("start_ue5", MethodAccess.Drive,
            "Deploy the lease's checkout's UE5 plugin (ue5-plugins/FFXBridge) to the UE5 project (paths in ffx-game-harness/harness.local.json), build the editor target (clearing the deployed plugin's Intermediate first when a header or the file set changed), launch the editor straight into a play session, and wait until the plugin answers from the play world; can take many minutes. A failed build returns its errors; the full log is ffx-game-harness/run/ue5-build.log. Needs the lease. UE5 mods (plugins in the project's Mods folder) are off unless listed in mods, which enables them, and the mods they depend on, for this session's build and editor only; Mods/loadorder still ranks the enabled ones. Never turn a mod on for everyone (its .uplugin's EnabledByDefault or the .uproject). When the harness's editor is already in a play session on this checkout's plugin source with the same mods (and, standalone, its FFX runs the checkout's current mod build) it is left running (already_running true); otherwise it is restarted. The reply's build is the checkout, content hash and mods the editor runs. With standalone the game starts FFX itself as it comes up, as a player's does (the harness's FFX stops first, and the checkout's mod is built and deployed for it); that FFX is the harness's like one from start_ffx, but it and the game end together: stopping either closes the other.",
            [Param.Optional("mods", ParamType.StringList, "UE5 mods to enable, by plugin name, e.g. [\"Spells\"]"),
             Param.Defaulted("standalone", ParamType.Boolean, false, "Run the project as the game, as it ships (-game, a 2560x1440 window like the play window's, no editor UI, straight into the default map), launching FFX itself")],
            async c => await ue5.StartAsync(c.Checkout, c.List("mods"), c.Bool("standalone"), c.Ct)),

        new("stop_ue5", MethodAccess.Drive,
            "Kill the UE5 editor the harness started. Never touches an editor the user started. Needs the lease.",
            [], c => Task.FromResult<object?>(new { Stopped = ue5.Stop() })) { Destructive = true },
    ];
}
