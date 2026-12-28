using System.Collections.Generic;
using System.Numerics;

namespace FfxUe5;

// Bot: The channel ffx.interaction. Each is an InteractableRecord's Id, or None. Started goes up as the player starts with one.
internal readonly record struct InteractionRecord(int InReach, int Active, uint Started)
{
    public const int None = -1;
}

// Bot: The channel ffx.interaction.things: all in the room the player can talk to, open or use now, wherever they are.
internal readonly record struct InteractablesRecord(List<InteractableRecord> Things);

// Bot: Id is its script's number in the room. Opened: the player has had what is in Gives.
internal readonly record struct InteractableRecord(
    int  Id,
    FfxInteractableKind Kind,
    bool Opened,
    List<TreasureRecord> Gives,
    List<ShopRecord> Shops);

internal enum FfxInteractableKind : byte { Person, Object, Chest, SaveSphere, Shop }

// Bot: The channel ffx.interaction.places, in field units and the order of the things, as people walk about.
internal readonly record struct InteractablePlacesRecord(List<Vector3> Places);

// Bot: The channel ffx.interaction.treasure, an event for each one FFX gives.
internal readonly record struct TreasureReceived(TreasureRecord Treasure, bool FromChest);

// Bot: Id is an item's or key item's, 0 for the others. Count is how many, or how much gil.
internal readonly record struct TreasureRecord(FfxTreasureKind Kind, int Id, string Name, int Count, OfferedGearRecord Gear);

internal enum FfxTreasureKind : byte { Gil, Item, KeyItem, Gear }

// Bot: A shop of one kind, with its prices as they are now.
internal readonly record struct ShopRecord(int Id, bool SellsGear, List<ShopOffer> Offers);

// Bot: ItemId is 0 in a shop that sells gear.
internal readonly record struct ShopOffer(int ItemId, OfferedGearRecord Gear, int Price);

// Bot: A weapon or piece of armour nobody has yet.
internal readonly record struct OfferedGearRecord(
    string Name,
    bool   Armor,
    int    Owner,
    int    Power,
    int    CriticalBonus,
    int    AbilitySlots,
    List<int> Abilities)
{
    public static readonly OfferedGearRecord None = new("", false, 0, 0, 0, 0, []);
}
