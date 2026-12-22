using System;
using System.Diagnostics;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Game thread. Starts each of FFX's frames: while UE5 is running, a frame starts only when UE5 releases one, and
// FFX's own limiter is held open. UE5 releases one at a time, so FFX runs in lockstep with it below FFX's own rate. When
// UE5 stops answering, FFX goes back to its limiter.
internal sealed unsafe class FrameGate
{
    // Bot: DAT_00c30e88, frames per flip. WinMain's limiter is its only reader and paces divider * 1/59.94s; 0 never sleeps.
    private const nint OffsetFlipDivider = 0x830E88;

    private static readonly long SpinTicks = Stopwatch.Frequency / 2000;

    // Bot: One for FFX's frame steps and its opening alike, as both count the same frames.
    public static readonly FrameGate Shared = new();

    private readonly uint*    _flipDivider = FhUtil.ptr_at<uint>(OffsetFlipDivider);
    private readonly BootHold _bootHold    = new(Environment.GetEnvironmentVariable(NativeDrawGate.LaunchFlag) != "1");

    private uint _cadence;

    public void AwaitBootRelease(FhLogger logger) => _bootHold.AwaitRelease(logger);

    // Bot: True when UE5 paces the frame, false when FFX's own limiter does.
    public bool BeginFrame(FhLogger logger)
    {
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

        FrameSequence.BeginStep(logger);
        return gated;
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
