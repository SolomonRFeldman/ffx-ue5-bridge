#include "GameState/FFXMonster.h"

#include "GameState/FFXStats.h"
#include "GameState/FFXStatusEffect.h"
#include "GameState/FFXTableRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMonster)

UFFXMonster* UFFXMonster::Make(UObject& Keeper, const FFFXMonsterRecord& Row)
{
    UFFXMonster* Monster = NewObject<UFFXMonster>(&Keeper);
    Monster->Row = MakePimpl<FFFXMonsterRecord>(Row);
    Monster->ResistedStatuses = UFFXStatusEffect::MakeEach(*Monster, Row.ResistedStatuses);
    Monster->Stats = UFFXStats::Make(*Monster, [Monster]() -> const FFFXStatsRecord& { return Monster->Row->Stats; });
    return Monster;
}

int32 UFFXMonster::GetId() const { return Row->Id; }
FString UFFXMonster::GetName() const { return Row->Name; }
FString UFFXMonster::GetSensorText() const { return Row->SensorText; }
FString UFFXMonster::GetScanText() const { return Row->ScanText; }
int32 UFFXMonster::GetHp() const { return Row->Hp; }
int32 UFFXMonster::GetMp() const { return Row->Mp; }
int32 UFFXMonster::GetOverkillThreshold() const { return Row->OverkillThreshold; }
UFFXStats* UFFXMonster::GetStats() const { return Stats; }
TArray<EFFXElement> UFFXMonster::GetAbsorbedElements() const { return Row->AbsorbedElements; }
TArray<EFFXElement> UFFXMonster::GetNullifiedElements() const { return Row->NullifiedElements; }
TArray<EFFXElement> UFFXMonster::GetResistedElements() const { return Row->ResistedElements; }
TArray<EFFXElement> UFFXMonster::GetWeakToElements() const { return Row->WeakToElements; }
TArray<UFFXStatusEffect*> UFFXMonster::GetResistedStatuses() const { return ObjectPtrDecay(ResistedStatuses); }
TArray<EFFXStatus> UFFXMonster::GetAutoStatuses() const { return Row->AutoStatuses; }
