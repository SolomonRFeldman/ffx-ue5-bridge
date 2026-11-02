using System.Numerics;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: Reads an actor's model points as magic DLLs get them (api 0x430, FUN_008354F0): each a bone of the
// model in world space, authored per model in its CHRDATA, recomputed every frame (FUN_008350F0). An unset
// point falls back to point 0, then the actor's root. Returned in render space (x and y negated), where
// ActorPlacementReader puts the render matrix.
internal static unsafe class ModelPointReader
{
    // Bot: FFX keeps points 0-21; point 22 lands on storage the same pass overwrites.
    public const int PointCount = 22;

    private const int ModelPointRva = 0x4354F0;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_ModelPoint(byte* actor, int point, Vector4* position);

    private static FhCallHandle<d_ModelPoint> ModelPoint => new(new FhCallLocation("FFX.exe", ModelPointRva));

    // Bot: Resolved on first use: an FhCallHandle resolves its address and takes Fahrenheit's call-table lock each
    // time one is made, which costs more than these per-frame calls. A hook's next link is fixed once installed.
    private static d_ModelPoint? _modelPoint;

    public static Vector3[] Read(byte* actor)
    {
        var points = new Vector3[PointCount];
        Vector4 position;
        for (int point = 0; point < PointCount; point++)
        {
            (_modelPoint ??= ModelPoint.fnptr!)(actor, point, &position);
            points[point] = new Vector3(-position.X, -position.Y, position.Z);
        }
        return points;
    }
}
