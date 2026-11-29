using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: The save data event scripts address: atel variables of location SaveData are offsets from save_data + 0x1EC
// (FUN_0086d4e0 clears that area on a new game), the offsets script var tables carry. story_progress is 0xA00.
internal static unsafe class ScriptSaveVariables
{
    private const int AreaStart = 0x1EC;

    public static bool TryWrite(int offset, int width, uint value, FhLogger log)
    {
        int areaLength = sizeof(Fahrenheit.FFX.SaveData) - AreaStart;
        if (width is not (1 or 2 or 4) || offset < 0 || offset > areaLength - width)
        {
            log.Warning($"[game-harness] script save variable {offset:X}+{width} isn't a 1, 2 or 4 byte value inside the {areaLength:X}-byte script area");
            return false;
        }

        byte* at = (byte*)Globals.save_data + AreaStart + offset;
        switch (width)
        {
            case 1: *at = (byte)value; break;
            case 2: *(ushort*)at = (ushort)value; break;
            default: *(uint*)at = value; break;
        }
        return true;
    }
}
