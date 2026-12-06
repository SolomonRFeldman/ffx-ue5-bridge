using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: Brings the harness's FFX to the field of a save with no menus: restarts FFX when a game is already loaded
// (keeping its debugger and display settings), skips the intro credits to the title screen, and has the mod load the
// save slot from Fahrenheit's active save set and jump to its room. The auto saves are copied aside first, since
// entering the room rewrites them.
internal sealed class SaveLoader(FfxLauncher launcher, HarnessOwnership ownership, AutoSaveGuard autoSave, FfxCommands ffx)
{
    private const string TitleLevelPrefix = "map/titl/";
    private const string IntroCredits     = "map/znkd/znkd06";
    private const string AutoSave         = "Autosave";

    private const int  TitlePresses = 4;
    private const uint TitleTicks   = 120;
    private const uint PressTicks   = 3;
    private const uint BootTicks    = 1800;
    private const uint FieldTicks   = 1800;

    public async Task<FfxSnapshot> LoadAsync(Checkout checkout, string save, CancellationToken ct)
    {
        int slot = SlotOf(save);

        await launcher.BuildModAsync(checkout, ct);
        RunnerBuild? running = ownership.Owned("FFX")?.Build;
        if (running != null && await ffx.IsTickingAsync(ct) && !AtBoot(ffx.LastSnapshot())) launcher.Stop();
        await launcher.StartBuiltAsync(checkout, running?.Debugger ?? false, running?.NativeDisplay ?? false, ct);
        await ReachTitleAsync(ct);

        autoSave.Protect();
        await ffx.LoadSaveAsync(slot, ct);
        return await ffx.WaitUntilAsync(s => s.Player != null && !AtBoot(s), FieldTicks, $"save '{save}' to load onto the field", ct);
    }

    // Bot: "Autosave" is slot 0 (ffx_000); a number names its slot.
    private static int SlotOf(string save) => save == AutoSave ? 0
        : int.TryParse(save, out int slot) && slot >= 0 ? slot
        : throw new HarnessException($"load takes \"{AutoSave}\" or a save slot number, not '{save}'");

    private static bool AtTitle(FfxSnapshot s) => s.Level.StartsWith(TitleLevelPrefix);

    private static bool AtBoot(FfxSnapshot s) => AtTitle(s) || s.Level == IntroCredits || s.Level.Length == 0;

    // Bot: The intro credits run on until Start skips them to the title.
    private async Task ReachTitleAsync(CancellationToken ct)
    {
        await ffx.WaitUntilAsync(s => s.Level.Length > 0, BootTicks, "FFX's first level", ct);
        for (int press = 0; press < TitlePresses && !AtTitle(await ffx.CurrentAsync(ct)); press++)
        {
            await ffx.PressAsync("Start", PressTicks, ct);
            try
            {
                await ffx.WaitUntilAsync(AtTitle, TitleTicks, "the title screen", ct);
            }
            catch (HarnessException) when (press < TitlePresses - 1)
            {
            }
        }
    }
}
