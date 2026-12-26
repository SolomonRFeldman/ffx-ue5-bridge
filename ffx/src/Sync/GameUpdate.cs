using System;

namespace FfxUe5;

// Bot: Game thread. One update of FFX as UE5 sees it, under one frame number: Ended once every mod's PostUpdate handler
// has run, then the channels cross, then Sent, which tells UE5 it is done. FFX updates after its frame step returns, so
// a step that never gets to it, as while paused, is ended as the next begins. One without an update only raises Skipped:
// UE5 releases no other step until it hears of this one, and keeps the last update's frame.
internal static class GameUpdate
{
    private static bool _stepEnded = true;
    private static bool _updated;

    public static event Action? Ended;
    public static event Action<uint>? Sent;
    public static event Action<uint>? Skipped;

    // Bot: Before the gate waits for UE5's release.
    public static void EndLastStep()
    {
        if (!_stepEnded) EndStep();
    }

    // Bot: Once released: UE5 sends once before each release, and FFX takes one release a step.
    public static void BeginStep()
    {
        _stepEnded = false;
        Ue5Channels.ReceiveFromUe5();
    }

    public static void MarkUpdated() => _updated = true;

    public static void EndStep()
    {
        _stepEnded = true;
        uint frameId = FrameSequence.Current;
        if (!_updated)
        {
            Skipped?.Invoke(frameId);
            return;
        }
        _updated = false;
        Ended?.Invoke();
        Ue5Channels.SendToUe5(frameId);
        Sent?.Invoke(frameId);
    }
}
