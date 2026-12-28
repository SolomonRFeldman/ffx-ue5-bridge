using System;
using System.Collections.Generic;
using System.Linq;
using System.Numerics;
using System.Threading;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: The walkmesh tool's answer: the room's text map, extent and exits, seen from where the player stands. An arena has
// no exits, as the ones FFX keeps meanwhile are the field room's.
internal sealed class RoomLayout(FfxCommands ffx, WalkmeshReader walkmesh, ExitsReader exits)
{
    public async Task<object> DescribeAsync(CancellationToken ct)
    {
        FfxSnapshot now = await ffx.CurrentAsync(ct);
        Walkmesh mesh = walkmesh.Current();
        IReadOnlyList<RoomExit> roomExits = now.InBattle ? [] : exits.Current();
        (Vector2 min, Vector2 max) = mesh.Bounds();
        Vector2? player = now.Player is { } at ? new Vector2(at.X, at.Z) : null;
        return new
        {
            now.Level,
            now.RoomId,
            Triangles = mesh.Triangles.Length,
            XRange = new[] { MathF.Round(min.X), MathF.Round(max.X) },
            ZRange = new[] { MathF.Round(min.Y), MathF.Round(max.Y) },
            now.Player,
            Exits = roomExits.Select(e => new
            {
                e.Index,
                Mark = WalkmeshMap.IndexMark(e.Index).ToString(),
                e.Armed,
                LeadsTo = e.Destinations,
                Line = new[] { Rounded(e.Start), Rounded(e.End) },
                Beyond = player is Vector2 from ? Rounded(e.Beyond(from, Walker.ExitOvershoot)) : null,
            }),
            Map = WalkmeshMap.Render(mesh, now.Player, roomExits),
        };
    }

    private static float[] Rounded(Vector2 point) => [MathF.Round(point.X, 1), MathF.Round(point.Y, 1)];
}
