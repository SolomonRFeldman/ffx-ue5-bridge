using Fahrenheit;

namespace FfxUe5;

// Bot: Whether FFX's battle results screen is open: the menu FUN_008aa780 registers as 0x11.
internal static class ResultsMenu
{
    // Bot: DAT_018408ec, a bit per open menu. The menu's own active byte stays set after the screen closes.
    private const nint OffsetOpenMenus = 0x14408EC;
    private const uint ResultsMenuBit  = 1u << 0x11;

    public static bool IsOpen => (FhUtil.get_at<uint>(OffsetOpenMenus) & ResultsMenuBit) != 0;
}
