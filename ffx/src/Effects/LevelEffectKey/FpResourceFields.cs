using System;
using System.Collections.Frozen;
using System.Collections.Generic;

namespace FfxUe5;

internal enum FpResourceKind { Shape, Model, VertexSet }

// Bot: One behaviour parameter field that holds a room-local resource index; null when unused (a negative s16,
// or 0xFFFF / 0xFFFFFFFF as a u32).
internal sealed record FpResourceField(int Offset, int Size, FpResourceKind Kind)
{
    public long? Read(ReadOnlySpan<byte> data, long position)
    {
        if (Size == 2)
        {
            short index = FpBytes.I16(data, position);
            return index < 0 ? null : index;
        }
        uint value = FpBytes.U32(data, position);
        return value is 0xFFFF or 0xFFFFFFFF ? null : value;
    }

    public string KindName => Kind switch
    {
        FpResourceKind.Shape => "shape",
        FpResourceKind.Model => "model",
        _ => "vertex set",
    };
}

// Bot: Which behaviour parameter fields index the room's shape, model and vertex-set tables. Read from FFX.exe:
// the ppp environment (*0xC3A4CC) holds the model table at +0x20 (0x20 stride), shapes at +0x24 (a pointer each)
// and vertex sets at +0x28 (8 stride), copied from fp header +0x14/+0x18/+0x1C by FUN_007169d0. Each behaviour
// gets its parameter block as its second argument; these are the fields it scales into those tables (e.g.
// pppDrawShape FUN_00740a70 reads data+4, pppVtMime FUN_0072eb20 data+4 and +8, pppKeMdlBmp FUN_007490d0 +0x24
// and +0x28, pppKeOfsPt FUN_0075cd30 +0x2C, pppVertexAp FUN_00757840 s16 +4, pppKeBornRnd2/3/5/6 u16 +4 to
// FUN_00769230).
internal static class FpResourceFields
{
    private static readonly string[] ShapeAt4 =
    [
        "pppDrawShape", "pppDrawShapeX", "pppDrawShapeRev", "pppDrawShapeField", "pppDrawShapeFieldRev",
        "pppDrawShapeFieldSpd", "pppDrawShapeFieldGlobal", "pppDrawShapeCamera", "pppDrawShapeCameraDisPos",
        "pppKeShpTail", "pppKeShpTail2", "pppKeShpTail3", "pppKeShpTailX", "pppKeShpTail2X", "pppKeShpTail3X",
        "pppKeShpTailPht", "pppKeLnsArnd", "pppKeLnsClm", "pppKeLnsCrn", "pppKeLnsFls", "pppKeLnsArndT",
        "pppKeLnsClmT", "pppKeLnsCrnT", "pppKeLnsFlsT", "pppNeiDrawShapePointLight",
    ];

    private static readonly string[] ModelAt4 =
    [
        "pppDrawMdl", "pppDrawMdlSemi", "pppDrawMdlTs", "pppDrawMdl2", "pppDrawMdl3", "pppDrawMdlTs2",
        "pppDrawMdlTs3", "pppDrawMdlSemi2", "pppDrawMdlSemi3", "pppDrawMdlSea", "pppDrawMdlInf",
        "pppDrawMdlLoop", "pppDrawMdlLoopZ", "pppDrawMdlLoopDisPos", "pppDrawMdlCamera",
        "pppDrawMdlCameraLoop", "pppDrawMdlBS", "pppDrawMdlRev", "pppDrawMdlPSim", "pppKeMdlTfd",
        "pppKeMdlTfdUv", "pppKeMdlTfd2", "pppKeMdlTfdUv2", "pppKeMdlTfd3", "pppKeMdlTfdUv3",
        "pppNeiDrawMdlPointLight", "pppNeiDrawMdlSemiPointLight", "pppNeiDrawMdlTsPointLight", "pppKeTkFade",
        "pppKeMdlDtt",
    ];

    private static readonly string[] VertexSetAt4 =
    [
        "pppVertexAp", "pppVertexApLc", "pppVertexApDisPos", "pppVertexApAt", "pppKeBornRnd",
        "pppKeBornRnd2", "pppKeBornRnd3", "pppKeBornRnd4", "pppKeBornRnd5", "pppKeBornRnd6",
    ];

    private static readonly FrozenDictionary<string, FpResourceField[]> FieldsByBehaviour = Build();

    public static IReadOnlyList<FpResourceField> Of(string behaviour) =>
        FieldsByBehaviour.TryGetValue(behaviour, out FpResourceField[]? fields) ? fields : [];

    private static FrozenDictionary<string, FpResourceField[]> Build()
    {
        var fields = new Dictionary<string, List<FpResourceField>>();
        void Add(string behaviour, int offset, int size, FpResourceKind kind)
        {
            if (!fields.TryGetValue(behaviour, out List<FpResourceField>? list)) fields[behaviour] = list = new();
            list.Add(new FpResourceField(offset, size, kind));
        }

        foreach (string name in ShapeAt4) Add(name, 4, 4, FpResourceKind.Shape);
        foreach (string name in ModelAt4) Add(name, 4, 4, FpResourceKind.Model);
        foreach (string name in VertexSetAt4) Add(name, 4, 2, FpResourceKind.VertexSet);
        Add("pppVtMime", 4, 4, FpResourceKind.Model);
        Add("pppVtMime", 8, 4, FpResourceKind.Model);
        Add("pppKeMdlBmp", 0x24, 4, FpResourceKind.Model);
        Add("pppKeMdlBmp", 0x28, 4, FpResourceKind.Model);
        Add("pppKeOfsPt", 0x2C, 4, FpResourceKind.Model);
        foreach (string name in new[] { "pppFpPointLightModel", "pppFpPointLightModelScl" }) Add(name, 0x10, 4, FpResourceKind.Model);
        foreach (string name in new[] { "pppFpPointLightVsf", "pppFpPointLightVsfScl" }) Add(name, 0x10, 2, FpResourceKind.VertexSet);
        Add("pppVertexAttend", 0x0C, 2, FpResourceKind.VertexSet);
        Add("pppDrawMdlPSim", 0x80, 2, FpResourceKind.VertexSet);

        var frozen = new Dictionary<string, FpResourceField[]>();
        foreach ((string name, List<FpResourceField> list) in fields) frozen[name] = list.ToArray();
        return frozen.ToFrozenDictionary();
    }
}
