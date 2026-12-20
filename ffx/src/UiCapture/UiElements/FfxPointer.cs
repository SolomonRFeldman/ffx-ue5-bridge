namespace FfxUe5;

// Bot: Whether an address read out of the game's own structures is worth dereferencing.
internal static unsafe class FfxPointer
{
    private const nuint LowestPlausibleAddress = 0xFFFF;

    // Bot: Compared unsigned because FFX.exe is LARGE_ADDRESS_AWARE and its pointers run above
    // 0x80000000, where a signed nint reads as negative.
    public static bool Plausible(nint address) => (nuint)address > LowestPlausibleAddress;
}
