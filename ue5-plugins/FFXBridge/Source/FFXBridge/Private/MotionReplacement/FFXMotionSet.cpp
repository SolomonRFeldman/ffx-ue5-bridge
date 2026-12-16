#include "MotionReplacement/FFXMotionSet.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMotionSet)

#if WITH_EDITOR

#include "CharacterAnimation/Motion/FFXMotionKey.h"
#include "Misc/DataValidation.h"

EDataValidationResult UFFXMotionSet::IsDataValid(FDataValidationContext& Context) const
{
    TArray<FString> Problems;
    TSet<TPair<int32, int32>> Listed;
    for (const FFFXMotionSetRow& Row : Rows)
    {
        int32 MotionId = 0;
        if (!FFXMotionKey::ToMotionId(Row.Motion, MotionId))
        {
            Problems.Add(FString::Printf(TEXT("'%s' isn't an FFX motion, e.g. c001_1093"), *Row.Motion));
            continue;
        }

        bool bListedTwice = false;
        Listed.Add({ MotionId, Row.Room }, &bListedTwice);
        if (bListedTwice) Problems.Add(FString::Printf(TEXT("%s is listed twice"), *Row.Describe()));
        if (Row.Animation.IsNull()) Problems.Add(FString::Printf(TEXT("%s has no animation"), *Row.Describe()));
    }

    for (const FString& Problem : Problems) Context.AddError(FText::FromString(Problem));
    return Problems.IsEmpty() ? Super::IsDataValid(Context) : EDataValidationResult::Invalid;
}

#endif
