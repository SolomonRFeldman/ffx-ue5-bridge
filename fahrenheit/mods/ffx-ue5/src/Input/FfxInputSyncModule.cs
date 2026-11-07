using System.IO;
using System.IO.MemoryMappedFiles;
using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

/// <summary>
///     Bot: Applies UE5-written buttons (FFXInputData.h) as an <see cref="IFfxPadSource"/>, pressing or releasing
///     every button, only while UE5's frame counter advanced within <see cref="StaleTimeoutSeconds"/>: a stale
///     all-zero block would otherwise read as "nothing pressed" and override the real controller forever.
/// </summary>
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed class FfxInputSyncModule : FhModule, IFfxPadSource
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
    private uint? _liveButtonMask;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.Read, _logger);

        FhApi.Events.Common.GameLoop.PreUpdate.subscribe(on_pre_update);
        FfxInput.Attach(this, priority: 0);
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
        _liveButtonMask = isLive ? _channel.ReadUInt32(OffsetButtonMask) : null;
        SyncTrace.Mark(SyncTraceEvent.FfxPreUpdate, frame, _liveButtonMask ?? 0);
    }

    public void Apply(FfxInputManager manager)
    {
        SyncTrace.Mark(SyncTraceEvent.FfxCommit, _channel.ReadUInt32(OffsetFrame), _channel.ReadUInt32(OffsetButtonMask), _liveButtonMask ?? 0);

        if (_liveButtonMask is not uint buttonMask)
            return;
        if (FrameGateChannel.InputAtCommit)
            buttonMask = _channel.ReadUInt32(OffsetButtonMask);

        for (int i = 0; i < _buttonOrder.Length; i++)
        {
            if ((buttonMask & (1u << i)) != 0) manager.Press(_buttonOrder[i]);
            else                                manager.Release(_buttonOrder[i]);
        }
    }
}
