using System.Collections.Generic;
using System.Numerics;

using Fahrenheit;
using Fahrenheit.Atel;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Where a room transition goes: Std 0x11's (room, entrance) arguments, -1 where the script computes one.
internal readonly record struct ExitDestination(short Room, short Entrance);

// Bot: Armed: FFX fires it when the player's move crosses Start-End.
internal sealed record ExitTrigger(ushort Worker, Vector3 Start, Vector3 End, bool Armed, IReadOnlyList<ExitDestination> Destinations);

// Bot: Reads the room's exits from the current script controller. Edge workers (script type 2) hold a segment that
// FUN_008680a0 tests the player's last move against each tick; a crossing requests the worker's touch entry, gated by
// its interaction flags. Exits are the edges whose touch entry calls Std 0x11, the room transition.
internal static unsafe class ExitTriggerSource
{
    private const byte EdgeScriptType = 2;
    private const int  TouchKind      = 4;

    private const ushort NoEntry = 0xFFFF;

    // Bot: DAT_00c52ae8, the entry point (u16 per interaction kind) FUN_008763e0 requests on edge and zone workers
    // whose own request table is null.
    private const nint OffsetDefaultEdgeEntries = 0x852AE8;

    // Bot: Std 0x54 stores the segment here (FUN_0086c2b0's shape block for script types 2 and 3); Std 0x7A lengthens it.
    private const int OffsetSegmentStart = 0x558;
    private const int OffsetSegmentEnd   = 0x588;

    public static List<ExitTrigger> Read()
    {
        var exits = new List<ExitTrigger>();
        AtelWorkerController* controller = Globals.Atel.current_controller;
        if (controller == null) return exits;

        for (int i = 0; i < controller->runnable_script_count; i++)
        {
            AtelBasicWorker* worker = controller->worker(i);
            if (worker->script_header == null || (byte)worker->script_header->script_type != EdgeScriptType) continue;

            ushort touchEntry = TouchEntry(worker);
            if (touchEntry == NoEntry || touchEntry >= worker->script_header->entry_point_count) continue;

            List<ExitDestination> destinations = ExitDestinationScanner.Scan(worker, touchEntry);
            if (destinations.Count == 0) continue;

            exits.Add(new ExitTrigger(
                worker->worker_idx,
                *(Vector3*)((byte*)worker + OffsetSegmentStart),
                *(Vector3*)((byte*)worker + OffsetSegmentEnd),
                (worker->field_interaction_flags & (1 << TouchKind)) != 0,
                destinations));
        }
        return exits;
    }

    private static ushort TouchEntry(AtelBasicWorker* worker)
        => worker->request_table != null
            ? worker->request_table[TouchKind]
            : FhUtil.get_at<ushort>(OffsetDefaultEdgeEntries + TouchKind * sizeof(ushort));
}
