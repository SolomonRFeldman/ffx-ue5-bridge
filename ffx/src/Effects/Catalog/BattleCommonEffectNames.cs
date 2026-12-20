using System;
using System.Collections.Generic;
using System.Globalization;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Names for FFX's battle common effect numbers: the status auras from FFX's own status tables, and the
// numbers its battle code plays directly.
internal static unsafe class BattleCommonEffectNames
{
    // Bot: Per status flag in Fahrenheit's order, 4 bytes: effNo, underwater effNo (0xFF none), 0, flags. Read by
    // the status aura code next to them; extra statuses at 0xC42420, temporal at 0xC42464.
    private const nint PermanentAurasRva = 0x8423E8;
    private const nint ExtraAurasRva     = 0x842420;
    private const nint TemporalAurasRva  = 0x842464;
    private const int  PermanentAuraCount = 12;
    private const int  ExtraAuraCount     = 16;
    private const int  TemporalAuraCount  = 13;
    private const int  AuraStride         = 4;
    private const byte NoEffect           = 0xFF;

    // Bot: Numbers FFX's battle code plays from battle common itself, found in the exe (FUN_0079ed40 element
    // auras, FUN_0079e8c0 deaths with chr+0xE10/+0xE11, the hit result path for the rest).
    private static readonly (int EffNo, string Name)[] PlayedByCode =
    [
        (0x02, "Hit result"), (0x03, "Hit result"), (0x04, "Hit result"), (0x05, "Hit result"),
        (0x06, "Hit result"), (0x07, "Hit result"), (0x0D, "Hit result"), (0x0E, "Hit result"), (0x15, "Hit result"),
        (0x49, "Hit result"), (0x4B, "Hit result"),
        (0x09, "Drain"), (0x0A, "Drain"), (0x4C, "Drain"), (0x4D, "Drain"),
        (0x0F, "Reflect bounce"),
        (0x1E, "Death"), (0x1F, "Death"), (0x37, "Death underwater"), (0x38, "Death underwater"),
        (0x29, "Death pattern"), (0x2A, "Enemy death (pyreflies)"), (0x2B, "Death pattern"), (0x2C, "Death pattern"),
        (0x39, "Death pattern"), (0x36, "Played by battle code"),
        (0x3C, "Fire weapon aura"), (0x3D, "Ice weapon aura"), (0x3E, "Thunder weapon aura"), (0x3F, "Water weapon aura"),
    ];

    public static SortedDictionary<int, SortedSet<string>> Read()
    {
        var names = new SortedDictionary<int, SortedSet<string>>();
        foreach ((int effNo, string name) in PlayedByCode) Add(names, effNo, name);

        AddAuras<StatusPermanentFlags>(names, PermanentAurasRva, PermanentAuraCount);
        AddAuras<StatusExtraFlags>(names, ExtraAurasRva, ExtraAuraCount);
        AddAuras<StatusTemporalFlags>(names, TemporalAurasRva, TemporalAuraCount);
        return names;
    }

    private static void AddAuras<TStatus>(SortedDictionary<int, SortedSet<string>> names, nint tableRva, int count) where TStatus : struct, Enum
    {
        byte* table = FhUtil.ptr_at<byte>(tableRva);
        for (int bit = 0; bit < count; bit++)
        {
            byte normal = table[bit * AuraStride], underwater = table[bit * AuraStride + 1];
            if (normal == NoEffect && underwater == NoEffect) continue;

            string status = StatusName<TStatus>(bit);
            if (normal != NoEffect) Add(names, normal, $"{status} aura");
            if (underwater != NoEffect && underwater != normal) Add(names, underwater, $"{status} aura underwater");
        }
    }

    // Bot: Fahrenheit's flag name, e.g. NUL_WATER as "Nul Water".
    private static string StatusName<TStatus>(int bit) where TStatus : struct, Enum
    {
        object flag = Enum.ToObject(typeof(TStatus), 1 << bit);
        string raw = Enum.GetName(typeof(TStatus), flag) ?? throw new InvalidOperationException($"{typeof(TStatus).Name} has no flag for bit {bit}");
        return CultureInfo.InvariantCulture.TextInfo.ToTitleCase(raw.Replace('_', ' ').ToLowerInvariant());
    }

    private static void Add(SortedDictionary<int, SortedSet<string>> names, int effNo, string name)
    {
        if (!names.TryGetValue(effNo, out SortedSet<string>? set)) names[effNo] = set = new SortedSet<string>(StringComparer.Ordinal);
        set.Add(name);
    }
}
