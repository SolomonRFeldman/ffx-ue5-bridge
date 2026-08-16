namespace FfxUe5;

// Bot: nuint, not nint: FFX is large-address-aware and pointers above 2GB are negative as nint,
// which silently rejects every real object.
internal static class NativePointer
{
    private const nuint SmallestPlausible = 0x10000;

    public static bool IsPlausible(nint pointer) => (nuint)pointer >= SmallestPlausible;
}
