#include "GameState/FFXCombatant.h"

#include "Engine/World.h"
#include "GameState/FFXBattleRecords.h"
#include "GameState/FFXBattleSubsystem.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXCombatant)

const FFFXCombatantRecord& UFFXCombatant::GetRecord() const
{
    CastChecked<UFFXBattleSubsystem>(GetOuter())->Refresh();
    return *Record;
}

bool UFFXCombatant::IsPresent() const
{
    GetRecord();
    return bPresent;
}

bool UFFXCombatant::GetMonster(FFFXMonster& Monster) const
{
    const FFFXMonster* Found = IsEnemy() ? GetWorld()->GetSubsystem<UFFXTableReader>()->Monsters.Find(GetRecord().ModelId) : nullptr;
    if (Found) Monster = *Found;
    return Found != nullptr;
}

UFFXCombatant* UFFXCombatant::GetDefeatedBy() const
{
    GetRecord();
    return DefeatedBy;
}

int32 UFFXCombatant::GetNumber() const { return GetRecord().Chr; }
FString UFFXCombatant::GetName() const { return GetRecord().Name; }
bool UFFXCombatant::IsEnemy() const { return FFXBattleRecords::IsEnemy(GetNumber()); }
bool UFFXCombatant::IsDefeated() const { return GetRecord().bDead; }
bool UFFXCombatant::IsOverkilled() const { return GetRecord().bOverkilled; }
int32 UFFXCombatant::GetHp() const { return GetRecord().Hp; }
int32 UFFXCombatant::GetMaxHp() const { return GetRecord().MaxHp; }
int32 UFFXCombatant::GetMp() const { return GetRecord().Mp; }
int32 UFFXCombatant::GetMaxMp() const { return GetRecord().MaxMp; }
int32 UFFXCombatant::GetOverdrive() const { return GetRecord().Overdrive; }
int32 UFFXCombatant::GetMaxOverdrive() const { return GetRecord().MaxOverdrive; }
int32 UFFXCombatant::GetStrength() const { return GetRecord().Strength; }
int32 UFFXCombatant::GetDefense() const { return GetRecord().Defense; }
int32 UFFXCombatant::GetMagic() const { return GetRecord().Magic; }
int32 UFFXCombatant::GetMagicDefense() const { return GetRecord().MagicDefense; }
int32 UFFXCombatant::GetAgility() const { return GetRecord().Agility; }
int32 UFFXCombatant::GetLuck() const { return GetRecord().Luck; }
int32 UFFXCombatant::GetEvasion() const { return GetRecord().Evasion; }
int32 UFFXCombatant::GetAccuracy() const { return GetRecord().Accuracy; }
TArray<EFFXElement> UFFXCombatant::GetStrikeElements() const { return GetRecord().StrikeElements; }
TArray<EFFXElement> UFFXCombatant::GetAbsorbedElements() const { return GetRecord().AbsorbedElements; }
TArray<EFFXElement> UFFXCombatant::GetNullifiedElements() const { return GetRecord().NullifiedElements; }
TArray<EFFXElement> UFFXCombatant::GetHalvedElements() const { return GetRecord().HalvedElements; }
TArray<EFFXElement> UFFXCombatant::GetWeakToElements() const { return GetRecord().WeakToElements; }
TArray<FFFXCurrentStatus> UFFXCombatant::GetStatuses() const { return GetRecord().Statuses; }
