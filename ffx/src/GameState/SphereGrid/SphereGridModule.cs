using System.IO;

using Fahrenheit;

namespace FfxUe5;

// Bot: Sends UE5 the sphere grid after each of FFX's updates, open or not, and its layout whenever a game has another grid.
[FhLoad(FhGameId.FFX)]
public sealed class SphereGridModule : FhModule
{
    private readonly StateSender<SphereGridRecord>       _channel       = Ue5Channels.SendState<SphereGridRecord>("ffx.sphere-grid");
    private readonly StateSender<SphereNodesRecord>      _nodesChannel  = Ue5Channels.SendState<SphereNodesRecord>("ffx.sphere-grid.nodes");
    private readonly StateSender<SphereGridLayoutRecord> _layoutChannel = Ue5Channels.SendState<SphereGridLayoutRecord>("ffx.sphere-grid.layout");

    private readonly SphereGridSource _source = new();
    private (FfxSphereGrid Grid, int NodeCount)? _layout;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        GameUpdate.Ended += Send;
        return true;
    }

    private void Send()
    {
        if (!FfxTables.AreLoaded) return;

        FfxSphereGrid grid = SphereGridSource.Grid;
        if (_layout?.Grid != grid)
        {
            SphereGridLayoutRecord layout = SphereGridLayouts.Read(grid);
            _layoutChannel.Set(layout);
            _layout = (grid, layout.Nodes.Count);
        }

        _channel.Set(SphereGridSource.Read());
        if (_source.ReadChangedNodes(_layout.Value.NodeCount) is SphereNodesRecord nodes) _nodesChannel.Set(nodes);
    }
}
