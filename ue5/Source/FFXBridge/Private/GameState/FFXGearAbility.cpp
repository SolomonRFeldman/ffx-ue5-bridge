#include "GameState/FFXGearAbility.h"

#include "GameState/FFXStatusEffect.h"
#include "GameState/FFXTableRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXGearAbility)

UFFXGearAbility* UFFXGearAbility::Make(UObject& Keeper, const FFFXGearAbilityRecord& Row)
{
    UFFXGearAbility* GearAbility = NewObject<UFFXGearAbility>(&Keeper);
    GearAbility->Row = MakePimpl<FFFXGearAbilityRecord>(Row);
    GearAbility->InflictedStatuses = UFFXStatusEffect::MakeEach(*GearAbility, Row.InflictedStatuses);
    GearAbility->ResistedStatuses = UFFXStatusEffect::MakeEach(*GearAbility, Row.ResistedStatuses);
    return GearAbility;
}

int32 UFFXGearAbility::GetId() const { return Row->Id; }
FString UFFXGearAbility::GetName() const { return Row->Name; }
FString UFFXGearAbility::GetDescription() const { return Row->Description; }
bool UFFXGearAbility::IsSos() const { return Row->bSos; }
TArray<EFFXElement> UFFXGearAbility::GetStrikeElements() const { return Row->StrikeElements; }
TArray<EFFXElement> UFFXGearAbility::GetAbsorbedElements() const { return Row->AbsorbedElements; }
TArray<EFFXElement> UFFXGearAbility::GetNullifiedElements() const { return Row->NullifiedElements; }
TArray<EFFXElement> UFFXGearAbility::GetResistedElements() const { return Row->ResistedElements; }
TArray<EFFXElement> UFFXGearAbility::GetWeakToElements() const { return Row->WeakToElements; }
TArray<UFFXStatusEffect*> UFFXGearAbility::GetInflictedStatuses() const { return ObjectPtrDecay(InflictedStatuses); }
TArray<UFFXStatusEffect*> UFFXGearAbility::GetResistedStatuses() const { return ObjectPtrDecay(ResistedStatuses); }
TArray<EFFXStatus> UFFXGearAbility::GetAutoStatuses() const { return Row->AutoStatuses; }
int32 UFFXGearAbility::GetStatIncrease() const { return Row->StatIncrease; }
TArray<EFFXStat> UFFXGearAbility::GetIncreasedStats() const { return Row->IncreasedStats; }
TArray<EFFXGearAbilityEffect> UFFXGearAbility::GetEffects() const { return Row->Effects; }
