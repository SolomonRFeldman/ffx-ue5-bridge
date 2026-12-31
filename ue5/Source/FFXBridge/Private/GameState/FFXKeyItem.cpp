#include "GameState/FFXKeyItem.h"

#include "Engine/World.h"
#include "GameState/FFXInventorySubsystem.h"
#include "GameState/FFXTableRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXKeyItem)

UFFXKeyItem* UFFXKeyItem::Make(UObject& Keeper, const FFFXKeyItemRecord& Row)
{
    UFFXKeyItem* KeyItem = NewObject<UFFXKeyItem>(&Keeper);
    KeyItem->Row = MakePimpl<FFFXKeyItemRecord>(Row);
    return KeyItem;
}

int32 UFFXKeyItem::GetId() const { return Row->Id; }
FString UFFXKeyItem::GetName() const { return Row->Name; }
FString UFFXKeyItem::GetDescription() const { return Row->Description; }
bool UFFXKeyItem::IsOwned() const { return GetWorld()->GetSubsystem<UFFXInventorySubsystem>()->Owns(Row->Id); }
