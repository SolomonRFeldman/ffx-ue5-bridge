using Fahrenheit;

namespace FfxUe5;

internal enum ScreenFilterMode : byte
{
    CrossFade             = 0,
    BlendFrame            = 1,
    FadeInFromBlack       = 2,
    FadeOutToBlack        = 3,
    FadeInFromWhite       = 4,
    FadeOutToWhite        = 5,
    ColourFlash           = 6,
    ColourOverlay         = 7,
    ColourOverlayAdditive = 8,
}

internal readonly record struct ScreenFilterSlot(
    ScreenFilterMode Mode,
    short FramesLeft,
    short Duration,
    short Target,
    short Step,
    byte R,
    byte G,
    byte B);

// Bot: FFX's post-process stack: five slots Sg_DrawFilter (0x42C140) walks every frame, each running
// while its bit is set in the active mask. Slot bytes are mode 0, rgb 1-3, frames left 4,
// duration 6, cross-fade target 8, step 10; only the published fields are read.
internal static class ScreenFilterTable
{
    public const int SlotCount = 5;

    private const nint ActiveMaskAddress = 0xF006BC;
    private const nint SlotArrayAddress  = 0xF006C0;
    private const nint SlotStride        = 16;

    public static unsafe uint ActiveMask => *FhUtil.ptr_at<uint>(ActiveMaskAddress);

    public static bool IsActive(uint mask, int slot) => (mask & (1u << slot)) != 0;

    public static unsafe ScreenFilterSlot Read(int slot)
    {
        byte* fields = FhUtil.ptr_at<byte>(SlotArrayAddress + slot * SlotStride);

        return new ScreenFilterSlot(
            (ScreenFilterMode)fields[0],
            *(short*)(fields + 4),
            *(short*)(fields + 6),
            *(short*)(fields + 8),
            *(short*)(fields + 10),
            fields[1],
            fields[2],
            fields[3]);
    }
}
