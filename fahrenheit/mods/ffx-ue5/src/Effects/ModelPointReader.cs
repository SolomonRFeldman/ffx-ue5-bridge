using System.Numerics;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: Reads an actor's model points as magic DLLs get them (api 0x430, FUN_008354F0): each a bone of the
// model in world space, authored per model in its CHRDATA, recomputed every frame (FUN_008350F0). An unset
// point falls back to point 0, then the actor's root. Returned in render space, where ActorPlacementReader puts
// the render matrix.
internal static unsafe class ModelPointReader
{
    // Bot: FFX keeps points 0-21; point 22 lands on storage the same pass overwrites.
    public const int PointCount = 22;

    private const int ModelPointRva = 0x4354F0;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_ModelPoint(byte* actor, int point, Vector4* position);

    private static readonly CachedCall<d_ModelPoint> ModelPoint = CachedCall<d_ModelPoint>.InFfx(ModelPointRva);

    public static Vector3[] Read(byte* actor)
    {
        var points = new Vector3[PointCount];
        Vector4 position;
        for (int point = 0; point < PointCount; point++)
        {
            ModelPoint.Function(actor, point, &position);
            points[point] = RenderSpace.FromField(position);
        }
        return points;
    }
}
