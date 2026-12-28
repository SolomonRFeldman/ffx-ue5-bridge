#include "GameState/FFXInventoryRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXInventoryRecords)

int32 FFFXInventoryRecord::CountOf(int32 ItemId) const
{
    const FFFXHeldItemRecord* Held = Items.FindByPredicate([ItemId](const FFFXHeldItemRecord& Item) { return Item.Id == ItemId; });
    return Held ? Held->Count : 0;
}

bool FFFXGearPieceRecord::IsSamePiece(const FFFXGearPieceRecord& Other) const
{
    if (Owner != Other.Owner || bArmor != Other.bArmor) return false;
    if ((bBrotherhood && Other.bBrotherhood) || (bCelestial && Other.bCelestial)) return true;
    return Power == Other.Power && CriticalBonus == Other.CriticalBonus
        && AbilitySlots == Other.AbilitySlots && bCelestial == Other.bCelestial;
}

const FFFXGearPieceRecord* FFFXGearRecord::InSlot(int32 Slot) const
{
    return Pieces.FindByPredicate([Slot](const FFFXGearPieceRecord& Piece) { return Piece.Slot == Slot; });
}

const FFFXGearPieceRecord* FFFXGearRecord::WornBy(int32 Character, bool bArmor) const
{
    return Pieces.FindByPredicate([Character, bArmor](const FFFXGearPieceRecord& Piece) { return Piece.IsWorn() && Piece.WornBy == Character && Piece.bArmor == bArmor; });
}
