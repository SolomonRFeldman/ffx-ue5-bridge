#include "GameState/FFXGear.h"

#include "Engine/World.h"
#include "GameState/FFXGearList.h"
#include "GameState/FFXInventoryRecords.h"
#include "GameState/FFXPartySubsystem.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXGear)

UFFXGear* UFFXGear::Make(UFFXGearList& List, const FFFXGearPieceRecord& Piece)
{
    UFFXGear* Gear = NewObject<UFFXGear>(&List);
    Gear->Record = MakePimpl<FFFXGearPieceRecord>(Piece);
    return Gear;
}

void UFFXGear::Follow(const FFFXGearPieceRecord& Piece)
{
    *Record = Piece;
}

void UFFXGear::Lose()
{
    bPresent = false;
    Record->Owner = INDEX_NONE;
    Record->WornBy = INDEX_NONE;
}

const FFFXGearPieceRecord& UFFXGear::Now() const
{
    CastChecked<UFFXGearList>(GetOuter())->Refresh();
    return *Record;
}

bool UFFXGear::IsPresent() const
{
    CastChecked<UFFXGearList>(GetOuter())->Refresh();
    return bPresent;
}

int32 UFFXGear::GetSlot() const { return Now().Slot; }
FString UFFXGear::GetName() const { return Now().Name; }
bool UFFXGear::IsArmor() const { return Now().bArmor; }
UFFXPartyMember* UFFXGear::GetOwner() const { return GetWorld()->GetSubsystem<UFFXPartySubsystem>()->GetMember(Now().Owner); }
bool UFFXGear::IsEquipped() const { return Now().IsWorn(); }
int32 UFFXGear::GetPower() const { return Now().Power; }
int32 UFFXGear::GetCriticalBonus() const { return Now().CriticalBonus; }
TArray<FFFXGearAbility> UFFXGear::GetAbilities() const { return GetWorld()->GetSubsystem<UFFXTableReader>()->GearAbilities.Describe(Now().Abilities); }
int32 UFFXGear::GetAbilitySlots() const { return Now().AbilitySlots; }
bool UFFXGear::IsCelestial() const { return Now().bCelestial; }
bool UFFXGear::IsBrotherhood() const { return Now().bBrotherhood; }
bool UFFXGear::IsHidden() const { return Now().bHidden; }
