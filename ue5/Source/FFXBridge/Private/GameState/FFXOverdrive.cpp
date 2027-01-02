#include "GameState/FFXOverdrive.h"

#include "GameState/FFXCommand.h"
#include "GameState/FFXPartyMember.h"
#include "GameState/FFXPartyState.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXOverdrive)

FString UFFXOverdrive::GetName() const
{
    const UFFXPartyMember& Member = *GetOuterUFFXPartyMember();
    const FFFXCharacterRecord* Character = Member.State->Tables.Characters.Find(Member.Id);
    return Character ? Character->OverdriveName : FString();
}

TArray<UFFXCommand*> UFFXOverdrive::GetCommands() const
{
    return GetOuterUFFXPartyMember()->GetAbilities().FilterByPredicate([](const UFFXCommand* Ability) { return Ability->GetCategory() == EFFXCommandCategory::Overdrive; });
}

float UFFXOverdrive::GetGauge() const
{
    const FFFXMemberRecord& Member = GetOuterUFFXPartyMember()->Now();
    return Member.FullOverdriveCharge > 0 ? static_cast<float>(Member.OverdriveCharge) / Member.FullOverdriveCharge : 0.0f;
}

bool UFFXOverdrive::IsReady() const { return GetGauge() >= 1.0f; }
EFFXOverdriveMode UFFXOverdrive::GetMode() const { return GetOuterUFFXPartyMember()->Now().OverdriveMode; }
TArray<EFFXOverdriveMode> UFFXOverdrive::GetLearnedModes() const { return GetOuterUFFXPartyMember()->Learned().OverdriveModes; }
