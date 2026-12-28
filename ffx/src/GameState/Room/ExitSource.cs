using System.Collections.Generic;
using System.Numerics;

using Fahrenheit;
using Fahrenheit.Atel;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads the room's exits from the current script controller. Edge workers (script type 2) hold a segment that
// FUN_008680a0 tests the player's last move against each tick; a crossing requests the worker's touch entry, gated by
// its interaction flags. Exits are the edges whose touch entry calls Std 0x11, the room transition.
internal sealed unsafe class ExitSource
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

    // Bot: By the address of an entry's code, which stays put while its room is in.
    private readonly Dictionary<nint, ExitDestination[]> _destinations = [];
    private readonly List<ExitRecord> _exits = [];
    private ushort _room;

    // Bot: Null when they are as they were: between rooms, and in battle, whose script isn't the room's. None in a battle a
    // scene goes straight into in another room, whose script FFX hasn't loaded yet.
    public ExitsRecord? Read()
    {
        if (RoomArrival.IsJumping) _destinations.Clear();
        if (!RoomArrival.IsIn) return null;
        if (FfxBattle.IsOn) return _room == FfxUiRooms.CurrentRoomId ? null : new ExitsRecord([]);

        _room = FfxUiRooms.CurrentRoomId;
        _exits.Clear();
        AtelWorkerController* controller = Globals.Atel.current_controller;
        for (int i = 0; controller != null && i < controller->runnable_script_count; i++)
        {
            AtelBasicWorker* worker = controller->worker(i);
            if (worker->script_header == null || (byte)worker->script_header->script_type != EdgeScriptType) continue;

            ushort touchEntry = TouchEntry(worker);
            if (touchEntry == NoEntry || touchEntry >= worker->script_header->entry_point_count) continue;

            ExitDestination[] destinations = DestinationsOf(worker, touchEntry);
            if (destinations.Length == 0) continue;

            _exits.Add(new ExitRecord(
                *(Vector3*)((byte*)worker + OffsetSegmentStart),
                *(Vector3*)((byte*)worker + OffsetSegmentEnd),
                (worker->field_interaction_flags & (1 << TouchKind)) != 0,
                destinations));
        }
        return new ExitsRecord([.. _exits]);
    }

    private ExitDestination[] DestinationsOf(AtelBasicWorker* worker, ushort entry)
    {
        nint code = (nint)(worker->code_ptr + worker->table_entry_points[entry]);
        if (!_destinations.TryGetValue(code, out ExitDestination[]? destinations))
            _destinations[code] = destinations = [.. ExitDestinationScanner.Scan(worker, entry)];
        return destinations;
    }

    private static ushort TouchEntry(AtelBasicWorker* worker)
        => worker->request_table != null
            ? worker->request_table[TouchKind]
            : FhUtil.get_at<ushort>(OffsetDefaultEdgeEntries + TouchKind * sizeof(ushort));
}
