using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: FFX's actor array ([CHR WORK], allocated by FUN_00825670).
internal static unsafe class ActorArray
{
    private const nint CountRva = 0x1FC44E0;

    public static int  Count => FhUtil.get_at<int>(CountRva);
    private static nint Base => (nint)Globals.actors;

    // Bot: Changes whenever FFX reallocates the array, on each event jump.
    public static (nint Base, int Count) Shape => (Base, Count);

    public static nint Address(int slot) => (nint)(Globals.actors + slot);

    // Bot: FFX tests the flag as a byte, where Fahrenheit's field is a ushort.
    public static bool IsEnabled(int slot) => (byte)Globals.actors[slot].chr_enabled != 0;

    public static bool TryReadEnabledModel(int slot, out ushort modelId)
    {
        modelId = Globals.actors[slot].chr_id;
        return IsEnabled(slot);
    }

    public static int SlotOf(nint actor) => (int)((Actor*)actor - Globals.actors);

    public static bool Holds(nint address)
    {
        nint offset = address - Base;
        return offset >= 0 && offset < (nint)Count * sizeof(Actor) && offset % sizeof(Actor) == 0;
    }
}
