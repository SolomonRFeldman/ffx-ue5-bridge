using Fahrenheit;

namespace FfxUe5;

// Bot: FFX's actor array ([CHR WORK], allocated by FUN_00825670: count at RVA 0x1FC44E0, base at
// 0x1FC44E4, 0x880 per actor). An actor's model id is at +0x00, its enabled flag at +0x02.
internal static unsafe class ActorArray
{
    private const int  Stride   = 0x880;
    private const nint CountRva = 0x1FC44E0;
    private const nint BaseRva  = 0x1FC44E4;

    public static int  Count => FhUtil.get_at<int>(CountRva);
    private static nint Base => FhUtil.get_at<nint>(BaseRva);

    // Bot: Changes whenever FFX reallocates the array, on each event jump.
    public static (nint Base, int Count) Shape => (Base, Count);

    public static nint Address(int slot) => Base + slot * Stride;

    public static bool IsEnabled(int slot) => ((byte*)Address(slot))[2] != 0;

    public static bool TryReadEnabledModel(int slot, out ushort modelId)
    {
        modelId = *(ushort*)Address(slot);
        return IsEnabled(slot);
    }

    public static int SlotOf(nint actor) => (int)((actor - Base) / Stride);

    public static bool Holds(nint address)
    {
        nint offset = address - Base;
        return offset >= 0 && offset < (nint)Count * Stride && offset % Stride == 0;
    }
}
