#include "CharacterAnimation/Motion/FFXMotionClipLibrary.h"

#include "CharacterAnimation/Motion/FFXMotionBankKey.h"
#include "CharacterAnimation/Motion/FFXMotionClip.h"
#include "CharacterAnimation/Motion/FFXMotionClipSampler.h"
#include "CharacterAnimation/Transport/FFXMotionBankMirror.h"

FFFXMotionClipLibrary::FFFXMotionClipLibrary(TSharedRef<FFXMotionBankMirror> InBanks, FFFXModelSkeleton InModel)
    : Banks(MoveTemp(InBanks))
    , Model(MoveTemp(InModel))
    , RestLocals(Model.RestLocals())
    , RestSampler(MakeRestSampler(Model))
{
}

TSharedRef<const FFFXMotionClipSampler> FFFXMotionClipLibrary::MakeRestSampler(const FFFXModelSkeleton& Model)
{
    FFFXMotionClip NoMotion;
    NoMotion.FrameCount = 1;

    TArray<int32> NoClipBones;
    NoClipBones.Init(INDEX_NONE, Model.Joints.Num());
    return MakeShared<FFFXMotionClipSampler>(MakeShared<const FFFXMotionClip>(MoveTemp(NoMotion)), MoveTemp(NoClipBones), Model);
}

TSharedPtr<const FFFXMotionClipSampler> FFFXMotionClipLibrary::Find(const FString& BankKey, int32 ClipIndex, FString& Error)
{
    if (const TMap<int32, TSharedRef<const FFFXMotionClipSampler>>* Clips = ClipsByBank.Find(BankKey))
    {
        if (const TSharedRef<const FFFXMotionClipSampler>* Cached = Clips->Find(ClipIndex)) return *Cached;
    }

    const TSharedPtr<const FFFXMotionClip> Clip = Banks->FindClip(BankKey, ClipIndex, Error);
    if (!Clip) return nullptr;

    TArray<int32> ClipBoneByJoint = Model.BindClip(FFXMotionBankKey::Owner(BankKey), Clip->BoneCount);
    return ClipsByBank.FindOrAdd(BankKey).Add(ClipIndex, MakeShared<FFFXMotionClipSampler>(Clip.ToSharedRef(), MoveTemp(ClipBoneByJoint), Model));
}
