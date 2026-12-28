using System;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: FFX's prices before a shop's own percentage, from files it loads only as a shop opens (FUN_008d6e40).
internal static unsafe class BasePrices
{
    private const int ShopModule       = 0x2F;
    private const int GearAbilityRates = 0;
    private const int ItemRates        = 1;
    private const int IndexMask        = 0xFFF;

    // Bot: FUN_00a5cbe0: what a piece of gear costs over its abilities, times how many slots it has and how many are empty.
    private const int              Bare          = 50;
    private const int              FourEmpty     = 100000;
    private static readonly float[] SlotFactors  = [1.0f, 1.0f, 1.5f, 3.0f, 5.0f];

    private static readonly Lazy<nint> _gearAbilities = new(() => ShopFile(GearAbilityRates));
    private static readonly Lazy<nint> _items         = new(() => ShopFile(ItemRates));

    public static int OfItem(int id) => Read(_items.Value, id);

    public static int OfGearAbility(int id) => Read(_gearAbilities.Value, id);

    public static int OfGear(in OfferedGearRecord gear)
    {
        int empty = Math.Max(gear.AbilitySlots - gear.Abilities.Count, 0);
        if (empty == SlotFactors.Length - 1) return FourEmpty;

        int abilities = 0;
        foreach (int ability in gear.Abilities) abilities += OfGearAbility(ability);
        return (int)((abilities + Bare) * SlotFactors[gear.AbilitySlots] * SlotFactors[empty]);
    }

    // Bot: Kept for good, as FFX's own tables are.
    public static nint ShopFile(int index)
    {
        string path = CdFiles.Path(ShopModule, index);
        nint file = (nint)CdFiles.Read(path, out _);
        return file != 0 ? file : throw new InvalidOperationException($"FFX has no shop file {path}");
    }

    private static int Read(nint file, int id) => (int)((Rate*)FfxCall.MsGetExcelData.fnptr!(id & IndexMask, file, null))->rate;
}
