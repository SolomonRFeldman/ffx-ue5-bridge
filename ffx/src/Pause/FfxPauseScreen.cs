using Fahrenheit;

namespace FfxUe5;

// Bot: FFX's own pause, the PAUSE over a dimmed picture that its Pause key opens. FFX doesn't open it in battle.
internal static unsafe class FfxPauseScreen
{
    // Bot: Raised by FUN_008ab3d0 as it opens, lowered by FUN_008ab340 once it has faded out.
    private const nint OffsetIsOpen = 0xF40828;

    // Bot: FUN_008ab340 adds the step to the fade each update: 0x40 is fully dimmed, and at 0x80 it closes PAUSE.
    private const nint OffsetFade     = 0xF40838;
    private const nint OffsetFadeStep = 0xF4083C;
    private const int  FadedOut       = 0x80;
    private const int  FadeOutStep    = 4;

    public static bool IsOpen => FhUtil.get_at<int>(OffsetIsOpen) != 0;

    // Bot: With FFX's next update.
    public static void Close()
    {
        if (!IsOpen) return;
        *FhUtil.ptr_at<int>(OffsetFade)     = FadedOut;
        *FhUtil.ptr_at<int>(OffsetFadeStep) = FadeOutStep;
    }
}
