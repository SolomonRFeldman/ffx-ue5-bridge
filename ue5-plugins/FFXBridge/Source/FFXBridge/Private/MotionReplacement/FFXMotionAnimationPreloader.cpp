#include "MotionReplacement/FFXMotionAnimationPreloader.h"

#include "Animation/AnimSequenceBase.h"
#include "Replacement/FFXReplacementSubsystem.h"

void FFXMotionAnimationPreloader::LoadBank(const FString& BankKey, const TArray<int32>& MotionIds)
{
    const UFFXReplacementSubsystem& Replacements = UFFXReplacementSubsystem::Get();
    const FBankAnimations* Held = Banks.Find(BankKey);
    if (Held && Held->ReplacementRevision == Replacements.GetRevision()) return;

    TArray<FSoftObjectPath> Animations;
    for (const int32 MotionId : MotionIds)
    {
        const TSoftObjectPtr<UAnimSequenceBase> Animation = Replacements.GetMotionReplacements().Find(MotionId);
        if (!Animation.IsNull()) Animations.AddUnique(Animation.ToSoftObjectPath());
    }

    // Bot: Requested before the previous handle goes, so an animation in both stays loaded.
    const TSharedPtr<FStreamableHandle> Loading = Animations.IsEmpty() ? nullptr : Streamable.RequestAsyncLoad(MoveTemp(Animations));
    Banks.Add(BankKey, { Replacements.GetRevision(), Loading });
}
