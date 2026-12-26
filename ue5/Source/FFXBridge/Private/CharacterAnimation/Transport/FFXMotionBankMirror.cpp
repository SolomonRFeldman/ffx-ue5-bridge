#include "CharacterAnimation/Transport/FFXMotionBankMirror.h"

#include "Channels/FFXChannelSubsystem.h"
#include "CharacterAnimation/Motion/FFXMotionClip.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMotionBankMirror)

const TCHAR* const FFXMotionBankMirror::StoreName = TEXT("ffx.motion-banks");

TArray<FString> FFXMotionBankMirror::Sync(UFFXChannelSubsystem& Channels)
{
    FFFXStoreFollower::FChanges Changes = Store.Follow(Channels);
    for (const FString& BankKey : Changes.Left) Banks.Remove(BankKey);

    for (const FString& BankKey : Changes.Arrived)
    {
        FFFXMirroredMotionBank Mirrored;
        if (!Channels.GetStored(StoreName, BankKey, Mirrored)) continue;

        Banks.Add(BankKey, UE::Tasks::Launch(UE_SOURCE_LOCATION, [Mirrored = MoveTemp(Mirrored)]() mutable { return Read(MoveTemp(Mirrored)); }));
    }
    return MoveTemp(Changes.Left);
}

TSharedPtr<const FFFXMotionClip> FFXMotionBankMirror::FindClip(const FString& BankKey, int32 ClipIndex, FString& Error)
{
    UE::Tasks::TTask<TSharedPtr<const FBank>>* Reading = Banks.Find(BankKey);
    if (!Reading)
    {
        Error = FString::Printf(TEXT("bank %s is not loaded in FFX (not in %s)"), *BankKey, StoreName);
        return nullptr;
    }

    if (!Reading->IsCompleted())
    {
        Error = FString::Printf(TEXT("bank %s is still being read"), *BankKey);
        return nullptr;
    }

    const TSharedRef<const FFFXMotionClip>* Clip = Reading->GetResult()->Clips.Find(ClipIndex);
    if (!Clip)
    {
        Error = FString::Printf(TEXT("bank %s holds no clip %d"), *BankKey, ClipIndex);
        return nullptr;
    }
    return *Clip;
}

void FFXMotionBankMirror::ForEachReadBank(TFunctionRef<void(const FString& BankKey, const TArray<int32>& MotionIds)> Visit)
{
    for (auto& [BankKey, Reading] : Banks)
    {
        if (Reading.IsCompleted()) Visit(BankKey, Reading.GetResult()->MotionIds);
    }
}

TSharedPtr<const FFXMotionBankMirror::FBank> FFXMotionBankMirror::Read(FFFXMirroredMotionBank Mirrored)
{
    const TSharedRef<FBank> Bank = MakeShared<FBank>();
    Bank->MotionIds = MoveTemp(Mirrored.MotionIds);
    for (const FFFXMirroredMotionClip& Each : Mirrored.Clips)
    {
        const TSharedRef<FFFXMotionClip> Clip = MakeShared<FFFXMotionClip>();
        FFFXMotionClip::Read(Each.Record, *Clip);
        Bank->Clips.Add(Each.Index, Clip);
    }
    return Bank;
}
