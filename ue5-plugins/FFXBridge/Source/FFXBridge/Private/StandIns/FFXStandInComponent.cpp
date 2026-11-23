#include "StandIns/FFXStandInComponent.h"

#if WITH_EDITOR

#include "Misc/DataValidation.h"
#include "Replacement/FFXEffectRules.h"

EDataValidationResult UFFXStandInComponent::IsDataValid(FDataValidationContext& Context) const
{
    const TArray<FString> Problems = FFXEffectRules::ProblemsOf(Claims);
    for (const FString& Problem : Problems) Context.AddError(FText::FromString(Problem));
    return Problems.IsEmpty() ? Super::IsDataValid(Context) : EDataValidationResult::Invalid;
}

#endif
