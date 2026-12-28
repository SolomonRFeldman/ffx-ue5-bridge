#include "GameState/FFXGear.h"

#include "Engine/World.h"
#include "GameState/FFXInventoryRecords.h"
#include "GameState/FFXPartySubsystem.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXGear)

UFFXGear* UFFXGear::Make(UObject& Outer, const FFFXGearPieceRecord& Piece)
{
    UFFXGear* Gear = NewObject<UFFXGear>(&Outer);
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

bool UFFXGear::IsPresent() const { return bPresent; }
int32 UFFXGear::GetSlot() const { return Record->Slot; }
FString UFFXGear::GetName() const { return Record->Name; }
bool UFFXGear::IsArmor() const { return Record->bArmor; }
UFFXPartyMember* UFFXGear::GetOwner() const { return GetWorld()->GetSubsystem<UFFXPartySubsystem>()->GetMember(Record->Owner); }
bool UFFXGear::IsEquipped() const { return Record->IsWorn(); }
int32 UFFXGear::GetPower() const { return Record->Power; }
int32 UFFXGear::GetCriticalBonus() const { return Record->CriticalBonus; }
TArray<FFFXGearAbility> UFFXGear::GetAbilities() const { return GetWorld()->GetSubsystem<UFFXTableReader>()->GearAbilities.Describe(Record->Abilities); }
int32 UFFXGear::GetAbilitySlots() const { return Record->AbilitySlots; }
bool UFFXGear::IsCelestial() const { return Record->bCelestial; }
bool UFFXGear::IsBrotherhood() const { return Record->bBrotherhood; }
bool UFFXGear::IsHidden() const { return Record->bHidden; }
