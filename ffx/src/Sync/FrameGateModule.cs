using System.IO;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Starts each of FFX's frame steps through the FrameGate. A fresh FFX first waits in its BootHold.
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed class FrameGateModule : FhModule
{
    // Bot: FUN_0062e340, WinMain's one call per frame: PInput::Update, then PApplication's tick.
    private const nint OffsetFrameStep = 0x22E340;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_FrameStep();

    private static FhCallHandle<d_FrameStep> Handle
        => new(new FhCallLocation("FFX.exe", OffsetFrameStep));

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (FhGlobal.game_id != FhGameId.FFX) return true;

        // Bot: An FFX killed while held leaves its generation behind.
        FrameGateChannel.BootHold = 0;
        FrameGateChannel.FfxSession = FfxSession.Id;

        if (!Handle.hook(this, h_frame_step))
            _logger.Warning("Failed to hook FFX's frame step; UE5 can't pace FFX.");
        return true;
    }

    private int h_frame_step()
    {
        FrameGate.Shared.AwaitBootRelease(_logger);
        GameUpdate.EndLastStep();
        FrameGate.Shared.BeginFrame(_logger);
        GameUpdate.BeginStep();
        return Handle.chain_from(h_frame_step).fnptr!();
    }
}
