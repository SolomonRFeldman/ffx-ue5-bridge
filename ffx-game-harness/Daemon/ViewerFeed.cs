using System;
using System.Collections.Generic;
using System.Linq;
using System.Numerics;

using FfxUe5;

namespace FfxGameHarness;

// Bot: The game as the viewer draws it: FFX's snapshot, the battle with everyone's place, and the room's walkmesh and exits.
internal sealed class ViewerFeed(GameHarnessClient driver, WalkmeshReader walkmesh, ExitsReader exits)
{
    private const string NotPublishing = "FFX isn't publishing";

    private sealed record Game(object? Snapshot, object? Battle, RoomView Room);

    private sealed record RoomView(string? MeshKey, string? MeshStatus, object? Mesh, IReadOnlyList<object> Exits);

    // Bot: The walkmesh comes along only when it isn't the one knownMeshKey names.
    public object Report(string? knownMeshKey)
    {
        try
        {
            if (!driver.IsPublishing) return new Game(null, null, NoRoom(NotPublishing));

            driver.RequireLayout();
            FfxSnapshot snapshot = driver.Read();
            return new Game(snapshot, Battle(snapshot), snapshot.InBattle ? NoRoom("in battle") : Room(knownMeshKey));
        }
        catch (HarnessException ex)
        {
            return new Game(new { Error = ex.Message }, null, NoRoom(NotPublishing));
        }
    }

    private static object? Battle(FfxSnapshot snapshot) => snapshot.Battle is not { Report: { } report, Enemies: { } enemies } battle ? null : new
    {
        Acting    = report.Acting == GameHarnessLayout.NoChr ? (int?)null : report.Acting,
        TurnOrder = report.TurnOrder.Select(chr => (int)chr),
        Targeting = report.Targeted()?.Select(chr => (int)chr),
        Fighters  = battle.Party.Concat(enemies).Select(f => new
        {
            f.Chr, Enemy = f.Chr >= GameHarnessLayout.FirstMonsterChr, f.Name, f.Hp, f.MaxHp, f.Mp, f.MaxMp, f.Status,
            Place = Place(snapshot.BattlePlaces[f.Chr!.Value]),
        }),
    };

    private static object? Place(GroundPlace place)
        => float.IsFinite(place.X) ? new { X = MathF.Round(place.X, 1), Z = MathF.Round(place.Z, 1), Facing = MathF.Round(place.Facing, 2) } : null;

    private RoomView Room(string? knownMeshKey)
    {
        IReadOnlyList<object> roomExits = Exits();
        try
        {
            (string key, Walkmesh mesh) = walkmesh.CurrentKeyed();
            return new RoomView(key, null, key == knownMeshKey ? null : Mesh(mesh), roomExits);
        }
        catch (HarnessException ex)
        {
            return new RoomView(null, ex.Message, null, roomExits);
        }
    }

    private static RoomView NoRoom(string status) => new(null, status, null, []);

    private static object Mesh(Walkmesh mesh) => new
    {
        Vertices  = Enumerable.Range(0, mesh.VertexCount).Select(v => Point(mesh.Ground(v))).ToArray(),
        Triangles = mesh.Triangles.Select((t, i) => new object[] { t.A, t.B, t.C, t.N0, t.N1, t.N2, mesh.IsWalkable(i) }).ToArray(),
    };

    private IReadOnlyList<object> Exits()
    {
        try
        {
            return exits.Current().Select(exit => (object)new
            {
                exit.Index, exit.Armed, Start = Point(exit.Start), End = Point(exit.End),
                LeadsTo = exit.Destinations.Select(d => new[] { d.Room, d.Entrance }),
            }).ToArray();
        }
        catch (HarnessException)
        {
            return [];
        }
    }

    private static float[] Point(Vector2 ground) => [MathF.Round(ground.X, 1), MathF.Round(ground.Y, 1)];
}
