#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Transport/FFXMirrorStore.h"
#include "Tasks/Task.h"

struct FFFXMotionClip;

// Bot: FFX's loaded motion banks as the mod's MotionBankMirror.cs mirrors them ('FXMB' v2), keyed by bank key. A
// bank's clips are read on a worker as soon as FFX lists it, and dropped once FFX unloads it. Game thread only.
class FFXBRIDGE_API FFXMotionBankMirror
{
public:
    FFXMotionBankMirror();

    bool Open();

    // Bot: Starts reading the banks FFX loaded since the last call, and returns those it unloaded.
    TArray<FString> Sync();

    // Bot: Null, with the reason, while the clip's bank is still being read, or when FFX hasn't loaded the bank or
    // the bank holds no such clip.
    TSharedPtr<const FFFXMotionClip> FindClip(const FString& BankKey, int32 ClipIndex, FString& Error);

    // Bot: The motions of each bank read so far, by bank key.
    void ForEachReadBank(TFunctionRef<void(const FString& BankKey, const TArray<int32>& MotionIds)> Visit);

private:
    struct FBank
    {
        TArray<int32> MotionIds;
        TMap<int32, TSharedRef<const FFFXMotionClip>> Clips;
        FString Error;
    };

    void ReadArrivedBanks();
    static TSharedPtr<const FBank> ReadBank(const FString& BankKey, const FString& SectionName, int32 Length);

    FFXMirrorStore Store;
    TMap<FString, UE::Tasks::TTask<TSharedPtr<const FBank>>> Banks;
};
