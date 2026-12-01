using System;
using System.Diagnostics;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: An FFX with no display of its own waits at its first frame step until UE5 plays or something that needs it running
// (ffx-game-harness, an editor tool) releases it, so it never runs its intro with nobody watching or driving it. Each FFX holds under a new generation, so a release
// written for an earlier one never matches.
internal sealed class BootHold(bool displayHidden)
{
    private static readonly TimeSpan Poll = TimeSpan.FromMilliseconds(5);

    private readonly uint _generation = (uint)Random.Shared.Next(1, int.MaxValue);

    private bool _pending = displayHidden;

    public void AwaitRelease(FhLogger logger)
    {
        if (!_pending) return;
        _pending = false;

        long started = Stopwatch.GetTimestamp();
        FrameGateChannel.BootHold = _generation;
        while (!FrameGateChannel.UeAlive && FrameGateChannel.BootHoldRelease != _generation)
        {
            FrameGateChannel.Heartbeat();
            Thread.Sleep(Poll);
        }
        FrameGateChannel.BootHold = 0;

        string releasedBy = FrameGateChannel.UeAlive ? "UE5" : "a release request";
        logger.Info($"[boot-hold] held at the first frame for {Stopwatch.GetElapsedTime(started).TotalSeconds:0.0}s, released by {releasedBy}");
    }
}
