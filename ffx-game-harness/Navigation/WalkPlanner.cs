using System;
using System.Collections.Generic;
using System.Numerics;

namespace FfxGameHarness;

// Bot: Plans a walk over the walkmesh: A* across walkable triangles, then the corridor is pulled taut into the few
// corners a walker has to turn at.
internal static class WalkPlanner
{
    // Bot: Field units kept between the path and a corridor's walls, at most a third of the gap it passes.
    private const float WallClearance = 6.0f;

    public static List<Vector2> Plan(Walkmesh mesh, int fromTriangle, Vector2 from, int toTriangle, Vector2 to)
    {
        List<int>? corridor = Corridor(mesh, fromTriangle, toTriangle)
            ?? throw new HarnessException($"no walkable route from triangle {fromTriangle} to triangle {toTriangle}: the target is cut off from the player");
        return PullTaut(mesh, corridor, from, to);
    }

    private static List<int>? Corridor(Walkmesh mesh, int from, int to)
    {
        var cost   = new Dictionary<int, float> { [from] = 0 };
        var parent = new Dictionary<int, int>();
        var open   = new PriorityQueue<int, float>();
        open.Enqueue(from, 0);

        Vector2 goal = mesh.Centroid(to);
        while (open.TryDequeue(out int current, out _))
        {
            if (current == to) return Unwind(parent, from, to);

            WalkTriangle t = mesh.Triangles[current];
            for (int edge = 0; edge < 3; edge++)
            {
                int next = t.Neighbour(edge);
                if (next < 0 || !mesh.IsWalkable(next)) continue;

                float nextCost = cost[current] + Vector2.Distance(mesh.Centroid(current), mesh.Centroid(next));
                if (cost.TryGetValue(next, out float known) && known <= nextCost) continue;

                cost[next]   = nextCost;
                parent[next] = current;
                open.Enqueue(next, nextCost + Vector2.Distance(mesh.Centroid(next), goal));
            }
        }
        return null;
    }

    private static List<int> Unwind(Dictionary<int, int> parent, int from, int to)
    {
        var corridor = new List<int> { to };
        while (corridor[^1] != from) corridor.Add(parent[corridor[^1]]);
        corridor.Reverse();
        return corridor;
    }

    // Bot: Walks straight at the goal while every portal ahead leaves it in view, else to the portal end that hides
    // it, and looks again from there.
    private static List<Vector2> PullTaut(Walkmesh mesh, List<int> corridor, Vector2 from, Vector2 to)
    {
        var portals = new List<(Vector2 Left, Vector2 Right)>();
        for (int i = 0; i + 1 < corridor.Count; i++) portals.Add(Portal(mesh, corridor[i], corridor[i + 1]));
        portals.Add((to, to));

        var path = new List<Vector2>();
        var here = new Waypoint(from, 0);
        while (here.NextPortal < portals.Count)
        {
            Waypoint next = NextTurn(portals, here);
            if (next.Spot != here.Spot) path.Add(next.Spot);
            here = next;
        }
        return path;
    }

    // Bot: A spot on the path and the first portal past it.
    private readonly record struct Waypoint(Vector2 Spot, int NextPortal);

    // Bot: The view from here narrows to what each portal lets through. A portal wholly outside it is round a corner:
    // the end that bounds the view on that side. One seen from behind is already passed, as a turn made with clearance
    // can stand a little beyond it.
    private static Waypoint NextTurn(List<(Vector2 Left, Vector2 Right)> portals, Waypoint here)
    {
        bool IsLeftOf(Vector2 spot, Vector2 bound) => Walkmesh.Cross(bound - here.Spot, spot - here.Spot) > 0;

        Waypoint? leftBound = null, rightBound = null;
        for (int i = here.NextPortal; i < portals.Count; i++)
        {
            (Vector2 left, Vector2 right) = portals[i];
            if (IsLeftOf(right, left)) continue;
            if (leftBound is { } l && IsLeftOf(right, l.Spot)) return l;
            if (rightBound is { } r && IsLeftOf(r.Spot, left)) return r;

            if (leftBound is null || !IsLeftOf(left, leftBound.Value.Spot)) leftBound = new Waypoint(left, i + 1);
            if (rightBound is null || !IsLeftOf(rightBound.Value.Spot, right)) rightBound = new Waypoint(right, i + 1);
        }
        return new Waypoint(portals[^1].Left, portals.Count);
    }

    private static (Vector2 Left, Vector2 Right) Portal(Walkmesh mesh, int from, int to)
    {
        WalkTriangle t = mesh.Triangles[from];
        int edge = t.N0 == to ? 0 : t.N1 == to ? 1 : 2;
        Vector2 a = mesh.Ground(t.Vertex(edge));
        Vector2 b = mesh.Ground(t.Vertex((edge + 1) % 3));

        // Bot: Seen from inside the triangle being left, b counter-clockwise of a means a is on the right.
        Vector2 inside = mesh.Centroid(from);
        (Vector2 left, Vector2 right) = Walkmesh.Cross(a - inside, b - inside) > 0 ? (b, a) : (a, b);

        float inset = Math.Min(WallClearance, Vector2.Distance(left, right) / 3);
        Vector2 across = Vector2.Normalize(right - left);
        return (left + across * inset, right - across * inset);
    }
}
