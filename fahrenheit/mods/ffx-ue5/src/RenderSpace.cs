using System.Numerics;

namespace FfxUe5;

// Bot: FFX's render space, where Phyre draws: FFX's world (field) space with x and y negated (FUN_0066d810).
internal static class RenderSpace
{
    private static readonly Matrix4x4 NegateXY = Matrix4x4.CreateScale(-1.0f, -1.0f, 1.0f);

    public static Vector3 FromField(Vector4 point) => new(-point.X, -point.Y, point.Z);

    // Bot: A row-vector transform into field space, made to land in render space.
    public static Matrix4x4 FromField(Matrix4x4 transform) => transform * NegateXY;
}
