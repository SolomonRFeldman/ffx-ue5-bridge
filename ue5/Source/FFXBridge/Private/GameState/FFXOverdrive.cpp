#include "GameState/FFXOverdrive.h"

#include "GameState/FFXPartyMember.h"
#include "GameState/FFXPartyRecords.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXOverdrive)

float UFFXOverdrive::GetGauge() const
{
    const FFFXMemberRecord& Member = GetOuterUFFXPartyMember()->Now();
    return Member.FullOverdriveCharge > 0 ? static_cast<float>(Member.OverdriveCharge) / Member.FullOverdriveCharge : 0.0f;
}

bool UFFXOverdrive::IsReady() const { return GetGauge() >= 1.0f; }
EFFXOverdriveMode UFFXOverdrive::GetMode() const { return GetOuterUFFXPartyMember()->Now().OverdriveMode; }
TArray<EFFXOverdriveMode> UFFXOverdrive::GetLearnedModes() const { return GetOuterUFFXPartyMember()->Learned().OverdriveModes; }
