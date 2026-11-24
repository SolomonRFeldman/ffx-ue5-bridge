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
    return MakeShared<FFFXMotionClipSampler>(MoveTemp(NoMotion), MoveTemp(NoClipBones), Model);
}

TSharedPtr<const FFFXMotionClipSampler> FFFXMotionClipLibrary::Find(const FString& BankKey, int32 ClipIndex)
{
    TMap<int32, TSharedPtr<const FFFXMotionClipSampler>>& Clips = ClipsByBank.FindOrAdd(BankKey);
    if (const TSharedPtr<const FFFXMotionClipSampler>* Cached = Clips.Find(ClipIndex)) return *Cached;
    return Clips.Add(ClipIndex, Load(BankKey, ClipIndex));
}

TSharedPtr<const FFFXMotionClipSampler> FFFXMotionClipLibrary::Load(const FString& BankKey, int32 ClipIndex) const
{
    FString Error;
    TConstArrayView<uint8> Record;
    if (!Banks->FindClipRecord(BankKey, ClipIndex, Record, Error))
    {
        UE_LOG(LogTemp, Error, TEXT("[actor-animation] clip %s/c%d unavailable: %s"), *BankKey, ClipIndex, *Error);
        return nullptr;
    }

    FFFXMotionClip Clip;
    FFFXMotionClip::Decode(Record, Clip);
    TArray<int32> ClipBoneByJoint = Model.BindClip(FFXMotionBankKey::Owner(BankKey), Clip.BoneCount);
    return MakeShared<FFFXMotionClipSampler>(MoveTemp(Clip), MoveTemp(ClipBoneByJoint), Model);
}
