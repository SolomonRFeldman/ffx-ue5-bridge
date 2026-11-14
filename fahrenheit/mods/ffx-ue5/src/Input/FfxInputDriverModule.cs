using System.IO;
using System.Runtime.InteropServices;
using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: Writes <see cref="FfxInput"/>'s state into FFX's input manager every frame, and hands the pad to
/// Fahrenheit's ImGui windows.</summary>
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed class FfxInputDriverModule : FhModule
{
    // Bot: FUN_006330e0, thiscall; FUN_00632a30's last step, before hold timers accumulate.
    private const nint OFFSET_INPUT_COMMIT = 0x2330E0;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_InputCommit(nint manager);

    private static FhCallHandle<d_InputCommit> Handle
        => new(new FhCallLocation("FFX.exe", OFFSET_INPUT_COMMIT));

    private readonly DirectInputPadFocusGuard _padFocusGuard = new();
    private readonly ImGuiPadFeed             _imGuiPadFeed  = new();

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (FhGlobal.game_id != FhGameId.FFX)
        {
            _logger.Warning("Input manager offset not yet mapped for this game; input driving disabled.");
            return true;
        }

        if (!Handle.hook(this, h_input_commit))
            _logger.Warning("Failed to hook the input manager commit; input driving disabled.");

        RenderingEvents.PlatformBound.Subscribe(on_platform_bound);

        if (!_padFocusGuard.Install(this))
            _logger.Warning("Failed to hook the Phyre device dispatch; a DirectInput pad will read D-pad Up while FFX is unfocused.");

        return true;
    }

    private void h_input_commit(nint manager)
    {
        var inputManager = new FfxInputManager(manager);
        FfxInput.Apply(inputManager);
        _imGuiPadFeed.Capture(inputManager);
        Handle.chain_from(h_input_commit).fnptr!(manager);
    }

    private void on_platform_bound(PlatformBoundEventArgs e)
    {
        if (!ImGuiPadFeed.ImGuiRunning)
        {
            _logger.Info("Fahrenheit's ImGui is off; no ImGui windows to feed the pad to.");
            return;
        }

        if (!_imGuiPadFeed.Install(this))
            _logger.Error("Could not hook ImGui's NewFrame; ImGui windows get no pad input from UE5 or the harness.");
    }
}
