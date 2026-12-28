using System.Collections.Generic;

namespace FfxUe5;

// Bot: The channel ffx.inventory. Items are in FFX's own order.
internal readonly record struct InventoryRecord(int Gil, List<HeldItemRecord> Items, List<int> KeyItems);

internal readonly record struct HeldItemRecord(int Id, int Count);

// Bot: The channel ffx.inventory.gear: every weapon and piece of armour the party has.
internal readonly record struct GearRecord(List<GearPieceRecord> Pieces);

// Bot: Slot is its place in FFX's list, which it keeps for as long as the party has it. WornBy is NoOne when nobody does.
internal readonly record struct GearPieceRecord(
    int    Slot,
    string Name,
    bool   Armor,
    int    Owner,
    int    WornBy,
    int    Power,
    int    CriticalBonus,
    int    AbilitySlots,
    List<int> Abilities,
    bool   Celestial,
    bool   Brotherhood,
    bool   Hidden)
{
    public const int NoOne = -1;
}
