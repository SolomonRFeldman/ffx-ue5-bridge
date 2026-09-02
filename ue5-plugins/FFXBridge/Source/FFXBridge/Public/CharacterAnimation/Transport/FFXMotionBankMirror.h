#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Transport/FFXMirrorStore.h"

// Bot: FFX's loaded motion banks as the mod's MotionBankMirror.cs mirrors them ('FXMB' v1), keyed by
// bank key. A bank is copied out on first use and dropped once FFX unloads it. Game thread only.
class FFXBRIDGE_API FFXMotionBankMirror
{
public:
    FFXMotionBankMirror();

    bool Open() { return Store.Open(); }

    // Bot: The clip's record exactly as FFX holds it.
    bool FindClipRecord(const FString& BankKey, int32 ClipIndex, TConstArrayView<uint8>& OutRecord, FString& Error);

    // Bot: Banks FFX has unloaded since the last call.
    TArray<FString> TakeUnloaded();

private:
    struct FBank
    {
        TArray<uint8> Payload;
        TMap<int32, TPair<int32, int32>> RecordByClip;
    };

    bool Load(const FString& BankKey, FBank& Out, FString& Error);

    FFXMirrorStore Store;
    TMap<FString, FBank> Banks;
};
