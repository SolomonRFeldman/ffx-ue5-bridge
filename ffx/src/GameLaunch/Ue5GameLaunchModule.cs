using System;
using System.IO;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Starts the UE5 game as FFX starts, and closes FFX once that game closes. Leaves UE5 to whoever launched FFX when UE5
// itself, launch-ffx.ps1 or ffx-game-harness did, and to the editor on a source build, whose mod folder holds no game.
[FhLoad(FhGameId.FFX)]
public sealed class Ue5GameLaunchModule : FhModule
{
    // Bot: Also set by the plugin's FFXGameProcess and launch-ffx.ps1.
    private const string NoLaunchFlag = "FFX_UE5_NO_GAME_LAUNCH";

    private const uint MessageBoxError = 0x10;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (ReasonNotToLaunch() is { } reason)
        {
            _logger.Info($"[game-launch] not starting UE5: {reason}");
            return true;
        }

        var game = new Ue5GameProcess(mod_context.Paths.ModDir.FullName);
        if (!game.IsInstalled)
        {
            _logger.Info("[game-launch] no packaged UE5 game beside the mod; FFX waits for the editor to play");
            return true;
        }

        try
        {
            _logger.Info($"[game-launch] started the UE5 game, pid {game.Start(on_game_exited)}");
        }
        catch (Exception e)
        {
            // Bot: FFX's own window is hidden, so without the game nothing would show.
            _logger.Error($"[game-launch] couldn't start the UE5 game: {e}");
            MessageBoxW(0, $"The UE5 game couldn't be started: {e.Message}", "FFX-UE5 Bridge", MessageBoxError);
            CloseFfx();
        }
        return true;
    }

    private static string? ReasonNotToLaunch()
    {
        foreach (string flag in new[] { NoLaunchFlag, GameHarnessLayout.LaunchFlag })
        {
            if (Environment.GetEnvironmentVariable(flag) != null) return $"{flag} is set";
        }
        return null;
    }

    private void on_game_exited()
    {
        _logger.Info("[game-launch] the UE5 game closed; closing FFX");
        CloseFfx();
    }

    // Bot: At once, with no exit handlers, as FFX's threads may be waiting on UE5; Fahrenheit reads any code but 0 as a crash.
    private static void CloseFfx() => TerminateProcess(-1, 0);

    [DllImport("kernel32.dll")]
    private static extern int TerminateProcess(nint process, uint exitCode);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int MessageBoxW(nint owner, string text, string caption, uint type);
}
