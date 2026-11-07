using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Proof of concept. While UE5's clock is on, FFX runs a frame only when UE5 releases one, and FFX's own limiter is
// held open. When UE5 stops answering, FFX goes back to its limiter.
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class FrameGateModule : FhModule
{
    // Bot: FUN_0062e340, WinMain's one call per frame: PInput::Update, then PApplication's tick.
    private const nint OffsetFrameStep = 0x22E340;

    // Bot: DAT_00c30e88, frames per flip. WinMain's limiter is its only reader and paces divider * 1/59.94s; 0 never sleeps.
    private const nint OffsetFlipDivider = 0x830E88;

    // Bot: DAT_00cc9cd8, the PApplication; when +0x3C is above 0 FUN_00627940 uses it for dt in place of the wall clock.
    private const nint OffsetApplication = 0x8C9CD8;
    private const int  ApplicationFixedDelta = 0x3C;

    private const float SecondsPerCadenceUnit = 1f / 59.94005994f;
    private const uint  MaxBacklogTicks       = 3;
    private static readonly long SpinTicks = Stopwatch.Frequency / 2000;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_FrameStep();

    private static FhCallHandle<d_FrameStep> Handle
        => new(new FhCallLocation("FFX.exe", OffsetFrameStep));

    private uint* _flipDivider;
    private int** _application;
    private uint  _cadence;
    private bool  _fixedDeltaApplied;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (FhGlobal.game_id != FhGameId.FFX) return true;

        byte* image = (byte*)Process.GetCurrentProcess().MainModule!.BaseAddress;
        _flipDivider = (uint*)(image + OffsetFlipDivider);
        _application = (int**)(image + OffsetApplication);

        if (!Handle.hook(this, h_frame_step))
            _logger.Warning("Failed to hook FFX's frame step; UE5 can't pace FFX.");
        return true;
    }

    private int h_frame_step()
    {
        bool gated = FrameGateChannel.ClockEnabled && FrameGateChannel.UeAlive;

        uint divider = *_flipDivider;
        if (divider != 0)
        {
            _cadence = divider;
            FrameGateChannel.Cadence = divider;
        }
        *_flipDivider = gated ? 0 : _cadence;
        ApplyFixedDelta(gated && FrameGateChannel.FixedDelta);

        if (gated) WaitForRelease();

        FrameSequence.BeginStep(_logger);
        SyncTrace.Mark(SyncTraceEvent.FfxStepBegin, FrameGateChannel.Consumed, _cadence, gated ? 1u : 0u);
        return Handle.chain_from(h_frame_step).fnptr!();
    }

    private void ApplyFixedDelta(bool fixedDelta)
    {
        int* application = *_application;
        if (application == null || (!fixedDelta && !_fixedDeltaApplied)) return;
        *(float*)((byte*)application + ApplicationFixedDelta) = fixedDelta ? _cadence * SecondsPerCadenceUnit : 0f;
        _fixedDeltaApplied = fixedDelta;
    }

    private static void WaitForRelease()
    {
        long spinUntil = Stopwatch.GetTimestamp() + SpinTicks;
        while (true)
        {
            uint released = FrameGateChannel.Released;
            uint consumed = FrameGateChannel.Consumed;
            int  pending  = unchecked((int)(released - consumed));
            if (pending > MaxBacklogTicks) consumed = released - MaxBacklogTicks;
            if (pending > 0)
            {
                FrameGateChannel.Consumed = consumed + 1;
                return;
            }
            if (!FrameGateChannel.ClockEnabled || !FrameGateChannel.UeAlive) return;

            if (Stopwatch.GetTimestamp() < spinUntil) Thread.SpinWait(50);
            else FrameGateChannel.ReleaseEvent.WaitOne(5);
        }
    }
}
