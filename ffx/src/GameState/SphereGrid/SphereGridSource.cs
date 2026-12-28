using System;
using System.Collections.Generic;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads the sphere grid from the save, which FFX writes as a node is activated and as the grid closes (FUN_00a5bb70). While it
// is open, where everyone stands is in the grid itself.
internal sealed unsafe class SphereGridSource
{
    private const nint SavedGridRva       = 0xD2EC7C;
    private const int  OffsetCurrentNodes = 0xF00;
    private const int  CharacterCount     = 7;

    private readonly MemoryWatch _nodes = new();

    private static byte* Saved => FhUtil.ptr_at<byte>(SavedGridRva);

    public static FfxSphereGrid Grid => (FfxSphereGrid)Globals.save_data->config_grid_type;

    public static SphereGridRecord Read()
    {
        bool open = *Globals.SphereGrid.is_open;
        List<int> currentNodes = [];
        for (int character = 0; character < CharacterCount; character++)
            currentNodes.Add(open ? Globals.SphereGrid.lpamng->party_infos[character].current_node_idx : ((ushort*)(Saved + OffsetCurrentNodes))[character]);
        return new SphereGridRecord(open, Grid, currentNodes);
    }

    // Bot: Null when they are as they were last read.
    public SphereNodesRecord? ReadChangedNodes(int count)
    {
        // Bot: Two bytes each: what it is, and who has activated it.
        var saved = new ReadOnlySpan<byte>(Saved, count * 2);
        if (!_nodes.HasChanged(saved)) return null;

        List<SphereNodeRecord> nodes = [];
        for (int node = 0; node < count; node++) nodes.Add(new SphereNodeRecord(saved[node * 2], saved[node * 2 + 1]));
        return new SphereNodesRecord(nodes);
    }
}
