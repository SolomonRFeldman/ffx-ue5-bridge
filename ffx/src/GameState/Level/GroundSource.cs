using System;
using System.Linq;
using System.Numerics;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Reads the walkmesh FFX has loaded, as FUN_0083d960 walks it, when it changes: another is loaded, a script remaps a
// triangle group or FFX starts or stops shading by it. Each triangle carries a 5-bit brightness per corner (VpaTri `upper`,
// bits 17-31); when an actor's flag 0x40000 (+0x194) is set, FUN_00834110 blends the corners of the triangle it stands
// on by distance each frame and eases its spot light (+0x36C) toward that, scaling all of its light by
// 0.15 + 0.85 x spot (FUN_0082ed50).
internal sealed unsafe class GroundSource
{
    private const nint TrianglesRva     = 0xF01A84;
    private const nint TriangleCountRva = 0xF01A88;
    private const nint VerticesRva      = 0xF01A8C;
    private const nint ScaleRva         = 0xF01A90; // Bot: vertices are field units times this
    private const nint NavMeshRva       = 0xF01A94;

    // Bot: DAT_013019d8[group], what a script made of groups FirstRemappedGroup on (FUN_0083e4e0).
    private const nint GroupRemapRva      = 0xF019D8;
    private const int  FirstRemappedGroup = 0x31;
    private const int  RemappedGroupCount = 15;

    // Bot: Per FUN_0083e4e0 with the player as the actor: 2 blocks everyone, 3 only NPCs, 15 only the player and 14 actors
    // with flag 0x198 bit 2, taken as blocking. Every other group walks.
    private static readonly int[] BlockedGroups = [2, 14, 15];

    // Bot: DAT_01300788, the actor FUN_0082d860 names as the player.
    private const nint       PlayerActorRva     = 0xF00788;
    private const ActorFlags TakesWalkmeshShade = (ActorFlags)0x40000;

    private const float CornerFullyLit = 31.0f;
    private const float Unlit          = 0.15f;
    private const float Lit            = 0.85f;

    private readonly record struct Identity(ushort Room, nint Triangles, int TriangleCount, nint Vertices, float Scale, bool Shaded);

    private readonly int[] _groupRemap = new int[RemappedGroupCount];
    private Identity? _read;

    // Bot: False when it is as it was last read. Without triangles when none is loaded.
    public bool TryReadChanged(out GroundRecord ground)
    {
        var now = new Identity(FfxUiRooms.CurrentRoomId, FhUtil.get_at<nint>(TrianglesRva), FhUtil.get_at<int>(TriangleCountRva),
                               FhUtil.get_at<nint>(VerticesRva), FhUtil.get_at<float>(ScaleRva), PlayerTakesShade() && !FfxBattle.IsOn);
        var remap = new ReadOnlySpan<int>(FhUtil.ptr_at<int>(GroupRemapRva + FirstRemappedGroup * sizeof(int)), RemappedGroupCount);

        ground = new GroundRecord([], [], false);
        if (now == _read && remap.SequenceEqual(_groupRemap)) return false;

        _read = now;
        remap.CopyTo(_groupRemap);
        bool loaded = now.Triangles != 0 && now.TriangleCount > 0 && now.Vertices != 0 && now.Scale != 0;
        if (loaded) ground = new GroundRecord(ReadPoints(now), ReadTriangles(now), now.Shaded);
        return true;
    }

    private static Vector3[] ReadPoints(Identity mesh)
    {
        var points = new Vector3[((VpaNavMesh*)FhUtil.get_at<nint>(NavMeshRva))->vertex_count];
        for (int index = 0; index < points.Length; index++)
        {
            VpaVertex vertex = ((VpaVertex*)mesh.Vertices)[index];
            points[index] = new Vector3(vertex.x, vertex.y, vertex.z) / mesh.Scale;
        }
        return points;
    }

    private GroundTriangle[] ReadTriangles(Identity mesh)
    {
        var triangles = new GroundTriangle[mesh.TriangleCount];
        for (int index = 0; index < triangles.Length; index++)
        {
            VpaTri* triangle = (VpaTri*)mesh.Triangles + index;
            int corners = triangle->upper;
            triangles[index] = new GroundTriangle(
                triangle->vertex_indices[0], triangle->vertex_indices[1], triangle->vertex_indices[2],
                triangle->neighbour_indices[0], triangle->neighbour_indices[1], triangle->neighbour_indices[2],
                !BlockedGroups.Contains(GroupInForce((int)triangle->collision_group)),
                LitAt(corners, 0), LitAt(corners, 1), LitAt(corners, 2));
        }
        return triangles;
    }

    private int GroupInForce(int group)
    {
        // Bot: No chain is longer than the table, unless a script made it loop.
        for (int step = 0; step < RemappedGroupCount && group is >= FirstRemappedGroup and < FirstRemappedGroup + RemappedGroupCount; step++)
            group = _groupRemap[group - FirstRemappedGroup];
        return group;
    }

    private static bool PlayerTakesShade()
    {
        Actor* player = (Actor*)FhUtil.get_at<nint>(PlayerActorRva);
        return player != null && (player->chr_flags & TakesWalkmeshShade) != 0;
    }

    private static float LitAt(int corners, int corner) => Unlit + Lit * ((corners >> (corner * 5)) & 31) / CornerFullyLit;
}
