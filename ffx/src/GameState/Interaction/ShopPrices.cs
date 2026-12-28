using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: The percentage of the base price FFX's shops ask. The script that opens one sets it first (Std 0x225), and the percentage in
// the shops' own rows goes unused.
internal static class ShopPrices
{
    public const int FullPercent = 100;

    private const nint PercentRva = 0xF26B6C;

    // Bot: A bit for each menu that is open, 12 and 13 the shops of gear and of items.
    private const nint OpenMenusRva = 0x14408EC;
    private const int  ShopMenus    = 1 << 12 | 1 << 13;

    // Bot: Whether a shop is open. Before that the percentage is the last one's.
    public static bool AreAsked => (FhUtil.get_at<int>(OpenMenusRva) & ShopMenus) != 0;

    public static int PercentNow => FhUtil.get_at<int>(PercentRva);

    public static int At(int percent, int basePrice) => Math.Max(basePrice * percent / FullPercent, 1);
}
