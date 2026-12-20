using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: While UE5 is running, FFX runs a frame only when UE5 releases one, and FFX's own limiter is held open. UE5
// releases one at a time, so FFX runs in lockstep with it below FFX's own rate. When UE5 stops answering, FFX goes back
// to its limiter. A fresh FFX first waits in its BootHold.
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class FrameGateModule : FhModule
{
    // Bot: FUN_0062e340, WinMain's one call per frame: PInput::Update, then PApplication's tick.
    private const nint OffsetFrameStep = 0x22E340;

    // Bot: DAT_00c30e88, frames per flip. WinMain's limiter is its only reader and paces divider * 1/59.94s; 0 never sleeps.
    private const nint OffsetFlipDivider = 0x830E88;

    private static readonly long SpinTicks = Stopwatch.Frequency / 2000;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_FrameStep();

    private static FhCallHandle<d_FrameStep> Handle
        => new(new FhCallLocation("FFX.exe", OffsetFrameStep));

    private uint*     _flipDivider;
    private uint      _cadence;
    private BootHold? _bootHold;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (FhGlobal.game_id != FhGameId.FFX) return true;

        _flipDivider = (uint*)((byte*)Process.GetCurrentProcess().MainModule!.BaseAddress + OffsetFlipDivider);
        _bootHold    = new BootHold(Environment.GetEnvironmentVariable(NativeDrawGate.LaunchFlag) != "1");
        // Bot: An FFX killed while held leaves its generation behind.
        FrameGateChannel.BootHold = 0;

        if (!Handle.hook(this, h_frame_step))
            _logger.Warning("Failed to hook FFX's frame step; UE5 can't pace FFX.");
        return true;
    }

    private int h_frame_step()
    {
        _bootHold!.AwaitRelease(_logger);
        FrameGateChannel.Heartbeat();

        uint divider = *_flipDivider;
        if (divider != 0)
        {
            _cadence = divider;
            FrameGateChannel.Cadence = divider;
        }

        // Bot: UE5 releases nothing until it knows FFX's cadence, so FFX doesn't wait before it has one to publish.
        bool gated = FrameGateChannel.UeAlive && _cadence != 0;
        *_flipDivider = gated ? 0 : _cadence;

        if (gated) WaitForRelease();

        FrameSequence.BeginStep(_logger);
        return Handle.chain_from(h_frame_step).fnptr!();
    }

    private static void WaitForRelease()
    {
        long spinUntil = Stopwatch.GetTimestamp() + SpinTicks;
        while (true)
        {
            uint released = FrameGateChannel.Released;
            if (released != FrameGateChannel.Consumed)
            {
                FrameGateChannel.Consumed = released;
                return;
            }
            if (!FrameGateChannel.UeAlive) return;
            FrameGateChannel.Heartbeat();

            if (Stopwatch.GetTimestamp() < spinUntil) Thread.SpinWait(50);
            else FrameGateChannel.ReleaseEvent.WaitOne(5);
        }
    }
}
