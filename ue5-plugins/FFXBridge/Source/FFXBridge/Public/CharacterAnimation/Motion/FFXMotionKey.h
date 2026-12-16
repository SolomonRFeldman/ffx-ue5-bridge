#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXModelPath.h"

// Bot: How an FFX motion is named to people: its model as FFXModelPath spells it, then its sequence id in 4 hex digits.
// c001_1093 is global motion id 0x00011093 (model << 16 | sequence id), n299_1000 is 0x212B1000. Rooms bring motions of
// their own, and two may give one id different acting.
namespace FFXMotionKey
{
    inline FString Of(int32 MotionId)
    {
        const uint16 ModelId = static_cast<uint16>(static_cast<uint32>(MotionId) >> 16);
        return FString::Printf(TEXT("%s_%04x"), *FPaths::GetBaseFilename(FFXModelPath::Describe(ModelId)), MotionId & 0xFFFF);
    }

    inline bool ToMotionId(const FString& Key, int32& OutMotionId)
    {
        FString Model, Sequence;
        uint16  ModelId = 0;
        if (!Key.Split(TEXT("_"), &Model, &Sequence) || Sequence.Len() != 4 || !FFXModelPath::FromName(Model, ModelId)) return false;

        for (const TCHAR Digit : Sequence)
        {
            if (!FChar::IsHexDigit(Digit)) return false;
        }

        OutMotionId = static_cast<int32>(uint32(ModelId) << 16 | FParse::HexNumber(*Sequence));
        return true;
    }

    // Bot: The room of a motion that isn't a room's own. FFX's rooms start at 16.
    inline constexpr int32 NoRoom = 0;

    // Bot: The room whose own motions a bank holds, such as 240 for m0001_room240_emg0 (the mod's MotionBankIdentity).
    inline int32 RoomOf(const FString& BankKey)
    {
        FString Owner, Room;
        return BankKey.Split(TEXT("_room"), &Owner, &Room) ? FCString::Atoi(*Room) : NoRoom;
    }
}
