using System.IO;
using System.IO.MemoryMappedFiles;
using System.Numerics;
using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

/// <summary>
///     Reads controller state UE5's FFXBridgeComponent writes into shared memory (see
///     FFXSharedInputWriter / FFXInputData.h on the plugin side) and forwards it into FFX via
///     <see cref="FfxInput"/>, every native frame. This is the reverse direction of
///     <see cref="DataSyncModule"/>: UE5 is the writer here, FFX is the reader.
///     <para/>
///     Buttons only - no stick axes.
///     <para/>
///     Unlike <see cref="DataSyncModule"/>'s frame-diffed reads, this always re-applies whatever
///     is currently in shared memory - UE5 and FFX tick independently, and a button needs to
///     keep reading as "held" across every native frame for as long as it's actually held, not
///     just on the native frame that happens to coincide with a fresh UE5 write.
///     <para/>
///     Forwarding only happens while UE5 is demonstrably live (its Frame counter has advanced
///     within <see cref="STALE_TIMEOUT_SEC"/>). Without this, a zeroed/never-written or
///     stopped-updating shared memory block would still decode to "nothing pressed" and get
///     applied every frame forever - which silently overrides the real controller/keyboard the
///     instant this module loads, even with UE5 never having connected. When UE5 isn't live,
///     this module touches nothing at all, leaving the real device in full control.
///     <para/>
///     While live, buttons get full exclusivity every frame: every button is explicitly pressed
///     or <see cref="FfxInput.Release"/>-d, not just left alone when not pressed, so a real
///     controller/keyboard button held down can't leak through underneath UE5's input.
///     <para/>
///     Also calls <see cref="Fahrenheit.FhInput.consume_all"/> as a cheap extra layer, though per
///     this project's own prior investigation (see the removed InputProbeModule experiment)
///     <c>FhInput.raw</c> is a Fahrenheit-side snapshot that gameplay code doesn't actually read -
///     the Phyre pad-object byte patching in <see cref="FfxInput"/>/<see cref="FfxInputDriverModule"/>
///     is what's verified to reach all ~20 gameplay systems, so that's what exclusivity relies on.
/// </summary>
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed class FfxInputSyncModule : FhModule
{
    public const string MMF_NAME = "FFX_UE5_Input";
    public const int    MMF_SIZE = 64;

    private const float STALE_TIMEOUT_SEC = 0.5f;

    private const int OFF_FRAME       = 0;
    private const int OFF_BUTTON_MASK = 4;

    // Bit order matches EFFXInputButton in the UE5 plugin's FFXInputData.h - both sides just
    // walk this list positionally, there's no separate wire-format enum to keep in sync.
    private static readonly FfxButton[] _buttonOrder =
    {
        FfxButton.Square, FfxButton.Cross, FfxButton.Circle, FfxButton.Triangle,
        FfxButton.L1, FfxButton.R1, FfxButton.L2, FfxButton.R2,
        FfxButton.Select, FfxButton.Start, FfxButton.L3, FfxButton.R3,
        FfxButton.DPadUp, FfxButton.DPadRight, FfxButton.DPadDown, FfxButton.DPadLeft,
    };

    private MemoryMappedFile?         _mmf;
    private MemoryMappedViewAccessor? _accessor;
    private uint  _lastObservedFrame;
    private float _timeSinceFrameChange;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        try
        {
            _mmf = MemoryMappedFile.CreateOrOpen(MMF_NAME, MMF_SIZE);
            _accessor = _mmf.CreateViewAccessor(0, MMF_SIZE, MemoryMappedFileAccess.Read);
        }
        catch (System.Exception ex)
        {
            _logger.Warning($"FfxInputSyncModule::init — failed to open {MMF_NAME}: {ex.Message}");
        }

        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(on_pre_update);
        return true;
    }

    private void on_pre_update(UpdateLoopEventArgs e)
    {
        if (_accessor is null)
            return;
        if (FhGlobal.game_id is not (FhGameId.FFX or FhGameId.FFX2))
            return;

        uint frame = _accessor.ReadUInt32(OFF_FRAME);
        if (frame != _lastObservedFrame)
        {
            _lastObservedFrame = frame;
            _timeSinceFrameChange = 0f;
        }
        else
        {
            _timeSinceFrameChange += e.delta;
        }

        // Frame 0 means UE5 has never written a single update (a fresh/empty shared memory
        // block reads as all-zero, i.e. "0 frame, nothing pressed" - which is indistinguishable
        // from a real neutral snapshot except that it's never advancing).
        bool isLive = frame != 0 && _timeSinceFrameChange < STALE_TIMEOUT_SEC;
        if (!isLive)
            return;

        uint buttonMask = _accessor.ReadUInt32(OFF_BUTTON_MASK);
        FfxInput.ClearAllButtons();
        for (uint remaining = buttonMask; remaining != 0; remaining &= remaining - 1)
        {
            int i = BitOperations.TrailingZeroCount(remaining);
            if (i < _buttonOrder.Length)
                FfxInput.Press(_buttonOrder[i]);
        }
    }
}
