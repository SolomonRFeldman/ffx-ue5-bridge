using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Unused today; kept for future per-element asset-replacement work — the shared chokepoint 60+
// UI shape/glyph functions call into.
internal static class FfxUiAccumulatorCalls
{
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    public unsafe delegate void d_TOAccumShapeQuad(float* vertexData, int textureId, int mode3, int mode4, float param5);
    public static FhMethodHandle<d_TOAccumShapeQuad> TOAccumShapeQuad
        => new(new FhMethodLocation("FFX.exe", 0x23F090));

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    public unsafe delegate void d_TOAccumGlyphQuad(byte* vertexData, int textureId, uint param3, uint param4, int param5);
    public static FhMethodHandle<d_TOAccumGlyphQuad> TOAccumGlyphQuad
        => new(new FhMethodLocation("FFX.exe", 0x240810));
}
