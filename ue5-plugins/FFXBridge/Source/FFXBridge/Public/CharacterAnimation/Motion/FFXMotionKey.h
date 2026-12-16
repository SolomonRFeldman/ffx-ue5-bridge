#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXModelPath.h"

// Bot: How an FFX motion is named to people: its model as FFXModelPath spells it, then its sequence id in 4 hex digits.
// c001_1093 is global motion id 0x00011093 (model << 16 | sequence id), n299_1000 is 0x212B1000.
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
}
