using System;
using System.Collections.Generic;
using System.Numerics;
using System.Text;

namespace FfxGameHarness;

// Bot: A top-down text map of the walkmesh for an agent to pick walk_to targets from; the walkmesh MCP tool's
// description is its legend.
internal static class WalkmeshMap
{
    private const int Columns = 80;
    private const int MaxRows = 32;

    public static string Render(Walkmesh mesh, PlayerState? player, IReadOnlyList<RoomExit> exits)
    {
        (Vector2 min, Vector2 max) = mesh.Bounds();
        Vector2 size = max - min;

        // Bot: Text cells are about twice as tall as wide, so a row spans two columns' worth of z.
        float cell = Math.Max(size.X / Columns, size.Y / (MaxRows * 2));
        float rowSpan = cell * 2;
        int columns = (int)Math.Ceiling(size.X / cell);
        int rows    = (int)Math.Ceiling(size.Y / rowSpan);

        var grid = new char[rows, columns];
        for (int row = 0; row < rows; row++)
            for (int column = 0; column < columns; column++)
                grid[row, column] = ' ';

        // Bot: Reachable last, so it wins wherever floors overlap.
        bool[] reachable = player is { Triangle: >= 0 } ? mesh.ReachableFrom(player.Triangle) : new bool[mesh.Triangles.Length];
        for (int i = 0; i < mesh.Triangles.Length; i++)
            if (!mesh.IsWalkable(i)) Rasterise(mesh, i, grid, min, max, cell, rowSpan, '#');
        for (int i = 0; i < mesh.Triangles.Length; i++)
            if (mesh.IsWalkable(i) && !reachable[i]) Rasterise(mesh, i, grid, min, max, cell, rowSpan, ':');
        for (int i = 0; i < mesh.Triangles.Length; i++)
            if (reachable[i]) Rasterise(mesh, i, grid, min, max, cell, rowSpan, '.');

        foreach (RoomExit exit in exits)
        {
            char mark = IndexMark(exit.Index);
            int steps = Math.Max(1, (int)Math.Ceiling(Vector2.Distance(exit.Start, exit.End) / (cell * 0.4f)));
            for (int i = 0; i <= steps; i++) Mark(grid, min, max, cell, rowSpan, Vector2.Lerp(exit.Start, exit.End, (float)i / steps), mark);
        }

        if (player != null)
        {
            var at = new Vector2(player.X, player.Z);
            if (player.StickForwardYaw is float yaw)
                Mark(grid, min, max, cell, rowSpan, at + new Vector2(MathF.Cos(yaw), MathF.Sin(yaw)) * rowSpan * 2, '^');
            Mark(grid, min, max, cell, rowSpan, at, '@');
        }

        var text = new StringBuilder();
        text.Append("x:".PadLeft(8));
        for (int column = 0; column < columns; column += 10)
            text.Append($"{min.X + (column + 0.5f) * cell,-10:0}");
        text.AppendLine();

        for (int row = 0; row < rows; row++)
        {
            text.Append($"{max.Y - (row + 0.5f) * rowSpan,6:0} |");
            for (int column = 0; column < columns; column++) text.Append(grid[row, column]);
            text.AppendLine();
        }
        return text.ToString();
    }

    public static char IndexMark(int index) => index < 10 ? (char)('0' + index) : index < 36 ? (char)('A' + index - 10) : '*';

    // Bot: Marks every cell the triangle covers, sampling it at under half a cell so slivers narrower than a cell show.
    private static void Rasterise(Walkmesh mesh, int triangle, char[,] grid, Vector2 min, Vector2 max, float cell, float rowSpan, char mark)
    {
        WalkTriangle t = mesh.Triangles[triangle];
        Vector2 a = mesh.Ground(t.A), b = mesh.Ground(t.B), c = mesh.Ground(t.C);
        float longest = Math.Max(Vector2.Distance(a, b), Math.Max(Vector2.Distance(b, c), Vector2.Distance(c, a)));
        int steps = Math.Max(1, (int)Math.Ceiling(longest / (cell * 0.4f)));
        for (int i = 0; i <= steps; i++)
            for (int j = 0; i + j <= steps; j++)
                Mark(grid, min, max, cell, rowSpan, a + (b - a) * i / steps + (c - a) * j / steps, mark);
    }

    private static void Mark(char[,] grid, Vector2 min, Vector2 max, float cell, float rowSpan, Vector2 point, char mark)
    {
        int column = (int)((point.X - min.X) / cell);
        int row    = (int)((max.Y - point.Y) / rowSpan);
        if (row >= 0 && row < grid.GetLength(0) && column >= 0 && column < grid.GetLength(1)) grid[row, column] = mark;
    }
}
