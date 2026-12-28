using System.Numerics;

using Fahrenheit;

namespace FfxUe5;

// Bot: The fog PhyreChrLitShader blends into FFX's characters, read from the block FFX binds as the scene constants'
// FogColor, FogNear, FogFar, FogCurve and FogLimit (found by value at runtime; it has no direct code references).
// Near and far are view depths in render units.
internal readonly record struct FfxLevelFog(Vector3 Colour, float Near, float Far, float Curve, float Limit)
{
    private const nint FogRva = 0x88FBD8;

    private const int OffColour = 0x00;
    private const int OffNear   = 0x10;
    private const int OffFar    = 0x14;
    private const int OffCurve  = 0x18;
    private const int OffLimit  = 0x1C;

    public static unsafe FfxLevelFog Read()
    {
        byte* fog = (byte*)FhUtil.ptr_at<nint>(FogRva);
        return new FfxLevelFog(*(Vector3*)(fog + OffColour), *(float*)(fog + OffNear), *(float*)(fog + OffFar),
                               *(float*)(fog + OffCurve), *(float*)(fog + OffLimit));
    }
}
