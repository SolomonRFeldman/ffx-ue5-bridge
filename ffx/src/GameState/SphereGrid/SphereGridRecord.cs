using System.Collections.Generic;

namespace FfxUe5;

// Bot: The channel ffx.sphere-grid: the grid of the game being played. CurrentNodes is where each of the seven stands.
internal readonly record struct SphereGridRecord(bool Open, FfxSphereGrid Grid, List<int> CurrentNodes);

// Bot: The channel ffx.sphere-grid.nodes, in the layout's order.
internal readonly record struct SphereNodesRecord(List<SphereNodeRecord> Nodes);

// Bot: Kind is its row in ffx.tables.sphere-node-kinds, which a sphere can change. ActivatedBy is a bit for each of the seven.
internal readonly record struct SphereNodeRecord(int Kind, int ActivatedBy);

// Bot: SaveData.config_grid_type's values.
internal enum FfxSphereGrid : byte { Original, Standard, Expert }

// Bot: The channel ffx.sphere-grid.layout, in the grid's own units, y down.
internal readonly record struct SphereGridLayoutRecord(List<SphereNodePlace> Nodes, List<SphereNodeLink> Links);

internal readonly record struct SphereNodePlace(int X, int Y);

internal readonly record struct SphereNodeLink(int From, int To);
