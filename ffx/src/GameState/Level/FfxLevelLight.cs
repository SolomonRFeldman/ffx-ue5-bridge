using System.Collections.Generic;
using System.Numerics;

using Fahrenheit;

namespace FfxUe5;

// Bot: A point light a room's event script places to light characters (FFX lights nothing else: the map's lighting is
// baked). Each frame FUN_008305a0 lights every actor from the lights within Radius of it, weighted
// 1 - (distance / Radius) ^ FalloffExponent. Colour is 0..1 (the script's 0..255).
internal readonly record struct FfxLevelLight(Vector3 FieldPosition, Vector3 Colour, float Radius, float FalloffExponent)
{
    // Bot: The table script calls 0x4023-0x4032 (FUN_00a78340..) fill: count lights of 0x2C bytes.
    private const nint TableRva = 0xF008CC;
    private const nint CountRva = 0xF008D0;
    private const int  Stride   = 0x2C;

    private const int OffPosition = 0x00;
    private const int OffColour   = 0x10;
    private const int OffRadius   = 0x20;
    private const int OffFalloff  = 0x24;
    private const int OffEnabled  = 0x28;

    public static unsafe void ReadEnabled(List<FfxLevelLight> into)
    {
        into.Clear();

        nint address = *FhUtil.ptr_at<nint>(TableRva);
        if (address == 0) return;

        int   count = *FhUtil.ptr_at<int>(CountRva);
        byte* table = (byte*)address;

        for (int index = 0; index < count; ++index)
        {
            byte* light = table + index * Stride;
            if (light[OffEnabled] == 0) continue;

            var position = (float*)(light + OffPosition);
            var colour   = (float*)(light + OffColour);
            into.Add(new FfxLevelLight(
                new Vector3(position[0], position[1], position[2]),
                new Vector3(colour[0], colour[1], colour[2]),
                *(float*)(light + OffRadius),
                *(float*)(light + OffFalloff)));
        }
    }
}
