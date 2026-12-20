#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"

// Bot: Keeps in memory the animations replacing the motions of the banks FFX has loaded. They load in the background as a
// bank arrives, so a motion finds its animation already loaded instead of loading it on the frame it starts.
class FFXMotionAnimationPreloader
{
public:
    // Bot: Does nothing for a bank it holds, unless the replacements have changed since.
    void LoadBank(const FString& BankKey, const TArray<int32>& MotionIds);
    void ForgetBank(const FString& BankKey) { Banks.Remove(BankKey); }

private:
    struct FBankAnimations
    {
        uint32 ReplacementRevision = 0;
        TSharedPtr<FStreamableHandle> Animations;
    };

    FStreamableManager Streamable;
    TMap<FString, FBankAnimations> Banks;
};
