#include "GameState/FFXItem.h"

#include "Engine/World.h"
#include "GameState/FFXActionEffect.h"
#include "GameState/FFXInventorySubsystem.h"
#include "GameState/FFXTableRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXItem)

UFFXItem* UFFXItem::Make(UObject& Keeper, const FFFXItemRecord& Row)
{
    UFFXItem* Item = NewObject<UFFXItem>(&Keeper);
    Item->Row = MakePimpl<FFFXItemRecord>(Row);
    Item->Effect = UFFXActionEffect::Make(*Item, Row.Effect);
    return Item;
}

int32 UFFXItem::GetId() const { return Row->Id; }
FString UFFXItem::GetName() const { return Row->Name; }
FString UFFXItem::GetDescription() const { return Row->Description; }
int32 UFFXItem::GetCount() const { return GetWorld()->GetSubsystem<UFFXInventorySubsystem>()->CountOf(Row->Id); }
bool UFFXItem::IsUsableInBattle() const { return Row->bUsableInBattle; }
bool UFFXItem::IsUsableOutsideBattle() const { return Row->bUsableOutsideBattle; }
UFFXActionEffect* UFFXItem::GetEffect() const { return Effect; }
