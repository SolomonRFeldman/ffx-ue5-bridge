#include "GameState/FFXInteractionRecords.h"

#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXInteractionRecords)

namespace
{
    FFFXOfferedGear DescribeGear(const FFFXOfferedGearRecord& Record, const UFFXTableReader& Tables)
    {
        FFFXOfferedGear Gear;
        Gear.Name = Record.Name;
        Gear.bArmor = Record.bArmor;
        Gear.Owner = Tables.Characters.Describe(Record.Owner);
        Gear.Power = Record.Power;
        Gear.CriticalBonus = Record.CriticalBonus;
        Gear.Abilities = Tables.GearAbilities.Describe(Record.Abilities);
        Gear.AbilitySlots = Record.AbilitySlots;
        return Gear;
    }

    FFFXShop DescribeShop(const FFFXShopRecord& Record, const UFFXTableReader& Tables)
    {
        FFFXShop Shop;
        Shop.Id = Record.Id;
        Shop.bSellsGear = Record.bSellsGear;
        for (const FFFXShopOfferRecord& Each : Record.Offers)
        {
            FFFXShopOffer& Offer = Shop.Offers.AddDefaulted_GetRef();
            if (Record.bSellsGear) Offer.Gear = DescribeGear(Each.Gear, Tables);
            else Offer.Item = Tables.Items.Describe(Each.ItemId);
            Offer.Price = Each.Price;
        }
        return Shop;
    }
}

FFFXTreasure FFXInteractionRecords::Describe(const FFFXTreasureRecord& Record, const UFFXTableReader& Tables)
{
    FFFXTreasure Treasure;
    Treasure.Kind = Record.Kind;
    Treasure.Name = Record.Name;
    Treasure.Count = Record.Count;
    if (Record.Kind == EFFXTreasureKind::Item) Treasure.Item = Tables.Items.Describe(Record.Id);
    if (Record.Kind == EFFXTreasureKind::KeyItem) Treasure.KeyItemId = Record.Id;
    if (Record.Kind == EFFXTreasureKind::Gear) Treasure.Gear = DescribeGear(Record.Gear, Tables);
    return Treasure;
}

FFFXInteractable FFXInteractionRecords::Describe(const FFFXInteractableRecord& Record, const UFFXTableReader& Tables)
{
    FFFXInteractable Interactable;
    Interactable.Id = Record.Id;
    Interactable.Kind = Record.Kind;
    Interactable.bOpened = Record.bOpened;
    for (const FFFXTreasureRecord& Treasure : Record.Gives) Interactable.Gives.Add(Describe(Treasure, Tables));
    for (const FFFXShopRecord& Shop : Record.Shops) Interactable.Shops.Add(DescribeShop(Shop, Tables));
    return Interactable;
}
