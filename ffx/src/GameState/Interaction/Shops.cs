using System;
using System.Collections.Generic;

using Fahrenheit.FFX;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Reads what FFX's shops sell, from files it loads only as one opens (FUN_008d6e40).
internal static unsafe class Shops
{
    private const int GearShops = 2;
    private const int ItemShops = 3;
    private const int ShopGear  = 4;

    private const int IndexMask = 0xFFF;

    private static readonly Lazy<nint> _gearShops = new(() => BasePrices.ShopFile(GearShops));
    private static readonly Lazy<nint> _itemShops = new(() => BasePrices.ShopFile(ItemShops));
    private static readonly Lazy<nint> _shopGear  = new(() => BasePrices.ShopFile(ShopGear));

    public static ShopRecord Read(int id, bool sellsGear, int pricePercent)
    {
        List<ShopOffer> offers = [];
        foreach (ushort offer in ((Shop*)Row(sellsGear ? _gearShops.Value : _itemShops.Value, id))->offers)
        {
            if (offer == 0) break;
            offers.Add(sellsGear ? OfGear(offer, pricePercent) : new ShopOffer(offer, OfferedGearRecord.None, ShopPrices.At(pricePercent, BasePrices.OfItem(offer))));
        }
        return new ShopRecord(id, sellsGear, offers);
    }

    private static ShopOffer OfGear(int offer, int pricePercent)
    {
        OfferedGearRecord gear = OfferedGear.Of(*(Equipment*)Row(_shopGear.Value, offer & IndexMask));
        return new ShopOffer(0, gear, ShopPrices.At(pricePercent, BasePrices.OfGear(gear)));
    }

    private static nint Row(nint file, int index) => FfxCall.MsGetExcelData.fnptr!(index, file, null);
}
