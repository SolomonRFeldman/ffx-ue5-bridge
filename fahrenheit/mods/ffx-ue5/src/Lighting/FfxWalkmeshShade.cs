using System.Collections.Generic;
using System.Numerics;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: One walkmesh triangle with how lit FFX finds a character standing at each corner: 0.15 dark to 1 fully lit.
internal readonly record struct FfxShadedTriangle(Vector3 A, Vector3 B, Vector3 C, float LitA, float LitB, float LitC);

// Bot: The shade FFX paints on the room's walkmesh. Each triangle carries a 5-bit brightness per corner (VpaTri `upper`,
// bits 17-31); when an actor's flag 0x40000 (+0x194) is set, FUN_00834110 blends the corners of the triangle it stands
// on by distance each frame and eases its spot light (+0x36C) toward that, scaling all of its light by
// 0.15 + 0.85 x spot (FUN_0082ed50).
internal static unsafe class FfxWalkmeshShade
{
    private const nint TrianglesRva     = 0xF01A84;
    private const nint TriangleCountRva = 0xF01A88;
    private const nint VerticesRva      = 0xF01A8C;
    private const nint ScaleRva         = 0xF01A90;

    // Bot: DAT_01300788, the actor FUN_0082d860 names as the player.
    private const nint PlayerActorRva    = 0xF00788;
    private const int  OffActorFlags     = 0x194;
    private const uint TakesWalkmeshShade = 0x40000;

    private const float CornerFullyLit = 31.0f;
    private const float Unlit          = 0.15f;
    private const float Lit            = 0.85f;

    // Bot: What the shade depends on, to republish only when it changes.
    public static (nint Triangles, nint Vertices, int Count, float Scale, bool Shaded) Identity()
        => (FhUtil.get_at<nint>(TrianglesRva), FhUtil.get_at<nint>(VerticesRva), FhUtil.get_at<int>(TriangleCountRva),
            FhUtil.get_at<float>(ScaleRva), IsShading());

    // Bot: The room's shaded triangles in field units; empty when the walkmesh isn't loaded, the player takes no shade
    // from it, or a battle is on, whose arena the field's walkmesh doesn't describe.
    public static void Read(List<FfxShadedTriangle> into)
    {
        into.Clear();

        var triangles = (VpaTri*)FhUtil.get_at<nint>(TrianglesRva);
        var vertices  = (VpaVertex*)FhUtil.get_at<nint>(VerticesRva);
        int count     = FhUtil.get_at<int>(TriangleCountRva);
        float scale   = FhUtil.get_at<float>(ScaleRva);
        if (triangles == null || vertices == null || count <= 0 || scale == 0 || !IsShading()) return;

        for (int index = 0; index < count; ++index)
        {
            VpaTri triangle = triangles[index];
            int corners = triangle.upper;
            into.Add(new FfxShadedTriangle(
                FieldPosition(vertices[triangle.vertex_indices[0]], scale),
                FieldPosition(vertices[triangle.vertex_indices[1]], scale),
                FieldPosition(vertices[triangle.vertex_indices[2]], scale),
                LitAt(corners, 0), LitAt(corners, 1), LitAt(corners, 2)));
        }
    }

    private static bool IsShading() => PlayerTakesShade() && Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0;

    private static bool PlayerTakesShade()
    {
        byte* player = (byte*)FhUtil.get_at<nint>(PlayerActorRva);
        return player != null && (*(uint*)(player + OffActorFlags) & TakesWalkmeshShade) != 0;
    }

    private static Vector3 FieldPosition(VpaVertex vertex, float scale) => new Vector3(vertex.x, vertex.y, vertex.z) / scale;

    private static float LitAt(int corners, int corner) => Unlit + Lit * ((corners >> (corner * 5)) & 31) / CornerFullyLit;
}
