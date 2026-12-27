#pragma once

#include "CoreMinimal.h"
#include "Channels/FFXChannelHandles.h"
#include "Tasks/Task.h"
#include "FFXMotionBankMirror.generated.h"

class UFFXChannelSubsystem;
struct FFFXMotionClip;

USTRUCT()
struct FFFXMirroredMotionClip
{
    GENERATED_BODY()

    UPROPERTY() int32 Index = 0;
    // Bot: As FFX holds it, for FFFXMotionClip::Read.
    UPROPERTY() TArray<uint8> Record;
};

// Bot: A piece of the store ffx.motion-banks, by the names of the mod's MotionBankMirror.cs.
USTRUCT()
struct FFFXMirroredMotionBank
{
    GENERATED_BODY()

    UPROPERTY() TArray<int32> MotionIds;
    UPROPERTY() TArray<FFFXMirroredMotionClip> Clips;
};

// Bot: FFX's loaded motion banks, from the store ffx.motion-banks, by bank key. A bank's clips are read on a worker as soon
// as FFX lists it, and dropped once FFX unloads it. Game thread only.
class FFXMotionBankMirror
{
public:
    explicit FFXMotionBankMirror(UFFXChannelSubsystem& Channels);
    ~FFXMotionBankMirror();

    // Bot: Starts reading the banks FFX loaded since the last call, and returns those it loaded, replaced or unloaded.
    TSet<FString> Sync();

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
    };

    static TSharedPtr<const FBank> Read(FFFXMirroredMotionBank Mirrored);

    void MarkChanged(const FString& BankKey) { Changed.Add(BankKey); }

    TFFXStoreReceiver<FFFXMirroredMotionBank> Store;
    TSet<FString> Changed;
    FDelegateHandle Subscription;
    TMap<FString, UE::Tasks::TTask<TSharedPtr<const FBank>>> Banks;
};
