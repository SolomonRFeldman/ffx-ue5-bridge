#include "StandIns/FFXStandInComponent.h"

#if WITH_EDITOR

#include "Misc/DataValidation.h"
#include "Replacement/FFXEffectRules.h"
#include "StandIns/FFXStandInAnimationCheck.h"

EDataValidationResult UFFXStandInComponent::IsDataValid(FDataValidationContext& Context) const
{
    TArray<FString> Problems = FFXEffectRules::ProblemsOf(Claims);

    const FFXStandInAnimationCheck::FResult Animation = FFXStandInAnimationCheck::Check(*this, Claims.Models);
    Problems.Append(Animation.Problems);
    for (const FString& Model : Animation.Unverified)
    {
        Context.AddWarning(FText::FromString(FString::Printf(TEXT("%s isn't dumped, so its FFX Pose settings can't be checked. Run Dump FFX while the game is open."), *Model)));
    }

    for (const FString& Problem : Problems) Context.AddError(FText::FromString(Problem));
    return Problems.IsEmpty() ? Super::IsDataValid(Context) : EDataValidationResult::Invalid;
}

#endif
