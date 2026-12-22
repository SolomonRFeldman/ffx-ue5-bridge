using System;
using System.Collections.Generic;

namespace FfxUe5;

internal readonly record struct ChrInfluence(ushort Bone, float Weight);

// Bot: Which bones place each PS2 vertex of a part, from the skeleton header's skins: FUN_00832110 poses every vertex by
// them each frame, before the cloth solver copies its pins from the result. A vertex no skin names stays on its part's
// bone. Kind 0 data is FUN_006ee570's, kind 1 FUN_006ed9e0's; in both, setting runs start a vertex and adding runs add to it.
internal static unsafe class ChrPartSkinReader
{
    private const int HeaderSkinCount = 0x08;
    private const int HeaderSkins     = 0x14;

    private const int SkinStride = 0x0C;
    private const int SkinBone   = 0x00;
    private const int SkinPart   = 0x02;
    private const int SkinKind   = 0x06;
    private const int SkinData   = 0x08;

    private const int    RunHeader          = 0x04;
    private const int    WholeVertexStride  = 8;
    private const int    WholeVertexIndex   = 6;
    private const int    PagedVertexStride  = 8;
    private const int    PagedVertexWeight  = 6;
    private const int    PagedVertexIndex   = 7;
    private const ushort PagesEnd           = 0xFFFF;
    private const int    SharedVertexStride = 10;
    private const int    SharedVertexIndex  = 6;
    private const int    SharedVertexWeight = 8;

    private const float PagedWeightUnit  = 1.0f / 255.0f;
    private const float SharedWeightUnit = 0.0001f;

    public static Dictionary<int, List<ChrInfluence>> Read(nint header, Func<nint, nint> resolve, int part)
    {
        Dictionary<int, List<ChrInfluence>> byVertex = new();
        ushort count = *(ushort*)(header + HeaderSkinCount);
        if (count == 0) return byVertex;

        nint skins = resolve(header + HeaderSkins);
        for (int index = 0; index < count; index++)
        {
            nint skin = skins + index * SkinStride;
            if (*(ushort*)(skin + SkinPart) != part) continue;

            ushort bone = *(ushort*)(skin + SkinBone);
            byte*  run  = ReadWhole((byte*)resolve(skin + SkinData), bone, byVertex);
            if (*(ushort*)(skin + SkinKind) == 0) ReadPaged(ReadPaged(run, bone, false, byVertex), bone, true, byVertex);
            else ReadShared(ReadShared(run, bone, false, byVertex), bone, true, byVertex);
        }
        return byVertex;
    }

    private static byte* ReadWhole(byte* run, ushort bone, Dictionary<int, List<ChrInfluence>> byVertex)
    {
        int count = *(ushort*)run;
        byte* vertex = run + RunHeader;
        for (int index = 0; index < count; index++, vertex += WholeVertexStride)
        {
            Place(byVertex, *(ushort*)(vertex + WholeVertexIndex), new ChrInfluence(bone, 1.0f), false);
        }
        return vertex;
    }

    // Bot: Runs of {u16 count, u16 page}, whose vertices give the low byte of their index, until a count of 0xFFFF.
    private static byte* ReadPaged(byte* run, ushort bone, bool adds, Dictionary<int, List<ChrInfluence>> byVertex)
    {
        while (*(ushort*)run != PagesEnd)
        {
            int count = *(ushort*)run, page = *(ushort*)(run + sizeof(ushort)) << 8;
            run += RunHeader;
            for (int index = 0; index < count; index++, run += PagedVertexStride)
            {
                Place(byVertex, page + run[PagedVertexIndex], new ChrInfluence(bone, run[PagedVertexWeight] * PagedWeightUnit), adds);
            }
        }
        return run + RunHeader;
    }

    private static byte* ReadShared(byte* run, ushort bone, bool adds, Dictionary<int, List<ChrInfluence>> byVertex)
    {
        int count = *(ushort*)run;
        byte* vertex = run + sizeof(ushort);
        for (int index = 0; index < count; index++, vertex += SharedVertexStride)
        {
            Place(byVertex, *(ushort*)(vertex + SharedVertexIndex), new ChrInfluence(bone, *(ushort*)(vertex + SharedVertexWeight) * SharedWeightUnit), adds);
        }
        return vertex;
    }

    private static void Place(Dictionary<int, List<ChrInfluence>> byVertex, int vertex, ChrInfluence influence, bool adds)
    {
        if (!byVertex.TryGetValue(vertex, out List<ChrInfluence>? influences)) byVertex[vertex] = influences = new();
        if (!adds) influences.Clear();
        influences.Add(influence);
    }
}
