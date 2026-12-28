using System;

using Fahrenheit;

namespace FfxUe5;

// Bot: The percentage of the base price FFX's shops ask. The script that opens one sets it first (Std 0x225), and the percentage in
// the shops' own rows goes unused.
internal static class ShopPrices
{
    public const int FullPercent = 100;

    private const nint PercentRva = 0xF26B6C;

    public static int PercentNow => FhUtil.get_at<int>(PercentRva);

    public static int At(int percent, int basePrice) => Math.Max(basePrice * percent / FullPercent, 1);
}
