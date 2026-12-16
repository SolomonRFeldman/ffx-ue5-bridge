#pragma once

#include "CoreMinimal.h"
#include "Misc/Parse.h"

// Bot: A motion bank's key, m{owner:X4}_{bank} (the mod's MotionBankIdentity.KeyFor). The owner is the
// model whose skeleton the bank's clips are authored on; every dumped clip's motion id carries it in its
// high half (3209 of 3209, 2026-10-21), the half FUN_00837ac0 compares with the playing model.
namespace FFXMotionBankKey
{
    inline constexpr int32 OwnerPrefixLength = 6;

    inline FString OwnerPrefix(uint16 Owner) { return FString::Printf(TEXT("m%04X_"), Owner); }

    // Bot: A party member's battle bank, and its first clip: the idle FFX starts each battle on (c00N_idle1 or _idle2).
    inline FString Battle(uint16 Owner) { return OwnerPrefix(Owner) + TEXT("g1"); }
    inline constexpr int32 BattleIdleClip = 0;

    // Bot: Whether a bank holds one room's motions, m0002_room19_emg0, rather than the model's own standing, walking and
    // battle ones.
    inline bool IsRoomOwned(const FString& BankKey) { return BankKey.Mid(OwnerPrefixLength).StartsWith(TEXT("room")); }

    inline uint16 Owner(const FString& BankKey)
    {
        return static_cast<uint16>(FParse::HexNumber(*BankKey.Mid(1, OwnerPrefixLength - 2)));
    }
}
