using System.IO;
using System.IO.MemoryMappedFiles;
using System.Numerics;
using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

/// <summary>
///     Forwards UE5-written controller state (buttons only, see FFXInputData.h) from shared memory
///     into FFX via <see cref="FfxInput"/> every native frame - re-applied, not frame-diffed,
///     since UE5 and FFX tick independently. Forwarding only happens while UE5 is demonstrably
///     live (frame counter advancing within <see cref="StaleTimeoutSeconds"/>); otherwise an
///     all-zero block would read as "nothing pressed" and override the real controller forever.
///     While live, every button is explicitly pressed or released each frame so a real device
///     can't leak through.
/// </summary>
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed class FfxInputSyncModule : FhModule
{
    public const string MmfName = "FFX_UE5_Input";
    public const int    MmfSize = 64;

    private const float StaleTimeoutSeconds = 0.5f;

    private const int OffsetFrame      = 0;
    private const int OffsetButtonMask = 4;

    // Bit order matches EFFXInputButton in the UE5 plugin's FFXInputData.h - both sides just
    // walk this list positionally, there's no separate wire-format enum to keep in sync.
    private static readonly FfxButton[] _buttonOrder =
    {
        FfxButton.Square, FfxButton.Cross, FfxButton.Circle, FfxButton.Triangle,
        FfxButton.L1, FfxButton.R1, FfxButton.L2, FfxButton.R2,
        FfxButton.Select, FfxButton.Start, FfxButton.L3, FfxButton.R3,
        FfxButton.DPadUp, FfxButton.DPadRight, FfxButton.DPadDown, FfxButton.DPadLeft,
    };

    private readonly SharedMemoryChannel _channel = new();

    private uint  _lastObservedFrame;
    private float _timeSinceFrameChange;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.Read, _logger);

        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(on_pre_update);
        return true;
    }

    private void on_pre_update(UpdateLoopEventArgs e)
    {
        if (!_channel.IsOpen)
            return;
        if (FhGlobal.game_id is not (FhGameId.FFX or FhGameId.FFX2))
            return;

        uint frame = _channel.ReadUInt32(OffsetFrame);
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
        bool isLive = frame != 0 && _timeSinceFrameChange < StaleTimeoutSeconds;
        if (!isLive)
            return;

        uint buttonMask = _channel.ReadUInt32(OffsetButtonMask);
        FfxInput.ClearAllButtons();
        for (uint remaining = buttonMask; remaining != 0; remaining &= remaining - 1)
        {
            int i = BitOperations.TrailingZeroCount(remaining);
            if (i < _buttonOrder.Length)
                FfxInput.Press(_buttonOrder[i]);
        }
    }
}
