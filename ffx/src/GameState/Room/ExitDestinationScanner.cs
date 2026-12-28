using System.Collections.Generic;

using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: Finds the room transitions (Std 0x11 calls) one script entry point makes, and their (room, entrance) where the
// bytecode pushes constants.
internal static unsafe class ExitDestinationScanner
{
    private const ushort RoomTransition = 0x0011;
    private const int    WorkedOut      = -1;

    public static List<ExitDestination> Scan(AtelBasicWorker* worker, int entry)
    {
        List<ExitDestination> destinations = [];
        foreach (ScriptCall call in ScriptCalls.Of(worker, entry))
            if (call.Function == RoomTransition)
                destinations.Add(new ExitDestination((short)(call.FromTop(2) ?? WorkedOut), (short)(call.FromTop(1) ?? WorkedOut)));
        return destinations;
    }
}
