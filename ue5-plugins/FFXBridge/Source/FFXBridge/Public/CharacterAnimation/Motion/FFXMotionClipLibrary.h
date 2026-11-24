#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

class FFFXMotionClipSampler;
class FFXMotionBankMirror;

// Bot: Decodes the clips one FFX model plays, its own and its related models', from FFX's mirrored
// motion banks as samplers of its joints, caching each by bank and clip until its bank unloads.
// A clip that fails to load is logged once and stays absent while its bank stays loaded. Game thread only.
class FFXBRIDGE_API FFFXMotionClipLibrary
{
public:
    FFFXMotionClipLibrary(TSharedRef<FFXMotionBankMirror> InBanks, FFFXModelSkeleton InModel);

    TSharedPtr<const FFFXMotionClipSampler> Find(const FString& BankKey, int32 ClipIndex);

    void ForgetBank(const FString& BankKey) { ClipsByBank.Remove(BankKey); }

    // Bot: Per FFX joint, the pose an actor of the model holds before any clip.
    const TArray<FMatrix>& GetRestLocals() const { return RestLocals; }

    // Bot: A one-frame clip that drives no joint, so every joint keeps its held pose: how FFX draws an actor it
    // plays no clip on (a spear in its owner's hand).
    const TSharedRef<const FFFXMotionClipSampler>& GetRestSampler() const { return RestSampler; }

    // Bot: The joints the samplers pose, with their names and parents.
    const FFFXModelSkeleton& GetModel() const { return Model; }

private:
    static TSharedRef<const FFFXMotionClipSampler> MakeRestSampler(const FFFXModelSkeleton& Model);
    TSharedPtr<const FFFXMotionClipSampler> Load(const FString& BankKey, int32 ClipIndex) const;

    TSharedRef<FFXMotionBankMirror> Banks;
    FFFXModelSkeleton         Model;
    TArray<FMatrix>           RestLocals;
    TSharedRef<const FFFXMotionClipSampler> RestSampler;

    TMap<FString, TMap<int32, TSharedPtr<const FFFXMotionClipSampler>>> ClipsByBank;
};
