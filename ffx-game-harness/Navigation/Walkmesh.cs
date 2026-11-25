using System;
using System.Collections.Generic;
using System.Numerics;

using FfxUe5;

namespace FfxGameHarness;

// Bot: One walkmesh triangle: vertex indices, the neighbour across edges v0-v1, v1-v2, v2-v0 (-1 a wall), its group.
public readonly record struct WalkTriangle(int A, int B, int C, int N0, int N1, int N2, int Group, int BattleZone)
{
    public int Vertex(int corner) => corner switch { 0 => A, 1 => B, _ => C };

    public int Neighbour(int edge) => edge switch { 0 => N0, 1 => N1, _ => N2 };
}

// Bot: A room's walkmesh in FFX's field units, as the player may walk it. Positions on it are (x, z) ground points.
public sealed class Walkmesh(Vector3[] vertices, WalkTriangle[] triangles, uint[] groupRemap)
{
    public WalkTriangle[] Triangles => triangles;

    public int VertexCount => vertices.Length;

    public Vector2 Ground(int vertex) => new(vertices[vertex].X, vertices[vertex].Z);

    public Vector2 Centroid(int triangle)
    {
        WalkTriangle t = triangles[triangle];
        return (Ground(t.A) + Ground(t.B) + Ground(t.C)) / 3;
    }

    // Bot: Per FUN_0083e4e0 with the player as the actor: group 2 blocks everyone, 3 only NPCs, 15 only the player,
    // 14 actors with flag 0x198 bit 2 (treated as blocking, the harness can't see the flag), 0x31-0x3F follow the
    // script remap. Every other group walks.
    public bool IsWalkable(int triangle) => !BlockedGroups.Contains(GroupInForce(triangle));

    private static readonly int[] BlockedGroups = [2, 14, 15];

    private int GroupInForce(int triangle)
    {
        var passed = new HashSet<int>();
        int group = triangles[triangle].Group;
        while (group is >= WalkmeshLayout.FirstRemappedGroup and < 0x40)
        {
            if (!passed.Add(group)) throw new HarnessException($"walkmesh group remap loops at triangle {triangle}");
            group = (int)groupRemap[group - WalkmeshLayout.FirstRemappedGroup];
        }
        return group;
    }

    public bool Contains(int triangle, Vector2 point)
    {
        WalkTriangle t = triangles[triangle];
        float d0 = Cross(Ground(t.B) - Ground(t.A), point - Ground(t.A));
        float d1 = Cross(Ground(t.C) - Ground(t.B), point - Ground(t.B));
        float d2 = Cross(Ground(t.A) - Ground(t.C), point - Ground(t.C));
        return (d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0);
    }

    // Bot: Which triangles a walk from triangle can reach. Rooms stack separate floors over the same ground
    // (bsil05's upper trail runs above the lower one), so a ground point means a triangle only within this set.
    public bool[] ReachableFrom(int triangle)
    {
        var reached = new bool[triangles.Length];
        var frontier = new Stack<int>();
        reached[triangle] = true;
        frontier.Push(triangle);
        while (frontier.TryPop(out int current))
        {
            for (int edge = 0; edge < 3; edge++)
            {
                int next = triangles[current].Neighbour(edge);
                if (next < 0 || reached[next] || !IsWalkable(next)) continue;
                reached[next] = true;
                frontier.Push(next);
            }
        }
        return reached;
    }

    // Bot: -1 when no triangle in the set is under point.
    public int Locate(Vector2 point, bool[] within)
    {
        for (int i = 0; i < triangles.Length; i++)
            if (within[i] && Contains(i, point)) return i;
        return -1;
    }

    public (int Triangle, Vector2 Point) Nearest(Vector2 point, bool[] within)
    {
        (int Triangle, Vector2 Point, float Distance) best = (-1, point, float.MaxValue);
        for (int i = 0; i < triangles.Length; i++)
        {
            if (!within[i]) continue;
            Vector2 closest = Contains(i, point) ? point : ClosestOnEdges(i, point);
            float distance = Vector2.Distance(closest, point);
            if (distance < best.Distance) best = (i, closest, distance);
        }
        return (best.Triangle, best.Point);
    }

    public (Vector2 Min, Vector2 Max) Bounds()
    {
        var min = new Vector2(float.MaxValue);
        var max = new Vector2(float.MinValue);
        foreach (WalkTriangle t in triangles)
            foreach (int v in new[] { t.A, t.B, t.C })
            {
                min = Vector2.Min(min, Ground(v));
                max = Vector2.Max(max, Ground(v));
            }
        return (min, max);
    }

    public static float Cross(Vector2 u, Vector2 v) => u.X * v.Y - u.Y * v.X;

    private Vector2 ClosestOnEdges(int triangle, Vector2 point)
    {
        WalkTriangle t = triangles[triangle];
        Vector2 best = point;
        float bestDistance = float.MaxValue;
        for (int edge = 0; edge < 3; edge++)
        {
            Vector2 a = Ground(t.Vertex(edge)), b = Ground(t.Vertex((edge + 1) % 3));
            Vector2 ab = b - a;
            float along = Math.Clamp(Vector2.Dot(point - a, ab) / ab.LengthSquared(), 0, 1);
            Vector2 closest = a + ab * along;
            float distance = Vector2.Distance(closest, point);
            if (distance < bestDistance) (best, bestDistance) = (closest, distance);
        }
        return best;
    }
}
