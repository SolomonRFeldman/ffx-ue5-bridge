using System.Collections.Concurrent;
using System.Threading;

using Fahrenheit;

namespace FfxUe5;

// Bot: Numbers FFX's frame steps (WinMain's one call per frame: input, game update, render). Each
// step presents exactly once (measured: 3349 steps, 3349 Presents through a battle), so a step's number is the frameId
// its game update is published under at PostUpdate and the one its Present stamps on the mirror pixels and filters.
// A step can begin before the previous one has presented, so Presents take the numbers in step order.
internal static class FrameSequence
{
    // Bot: Measured at most two steps begun and not yet presented; a third means a step never presented.
    private const int MaxUnpresented = 2;

    private static readonly ConcurrentQueue<uint> _unpresented = new();
    private static uint _current;
    private static uint _lastPresented;
    private static int _dropped;

    public static uint Current => Volatile.Read(ref _current);

    // Bot: Game thread, as FFX's frame step begins.
    public static void BeginStep(FhLogger logger)
    {
        while (_unpresented.Count >= MaxUnpresented && _unpresented.TryDequeue(out uint never))
        {
            if (++_dropped % 30 == 1) logger.Warning($"[frame-sequence] frame {never} never presented ({_dropped} so far)");
        }

        uint frameId = _current + 1;
        _unpresented.Enqueue(frameId);
        Volatile.Write(ref _current, frameId);
    }

    // Bot: Render thread, while drawing: the frame its Present will take, if a step is behind it.
    public static bool TryPeekUnpresented(out uint frameId) => _unpresented.TryPeek(out frameId);

    // Bot: Render thread, at Present. A Present with no step behind it (FFX makes a few at boot and loads) has no frame
    // of its own: stepped is false and it carries the last frame's number.
    public static uint TakeForPresent(out bool stepped)
    {
        stepped = _unpresented.TryDequeue(out uint frameId);
        if (stepped) _lastPresented = frameId;
        return _lastPresented;
    }
}
