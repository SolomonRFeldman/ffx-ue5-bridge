#pragma once

#include "CoreMinimal.h"

// Bot: The mod's motion name table: global motion id (model << 16 | sequence id) -> FFX's own name
// for that motion, e.g. c002_turn_left.
class FFFXMotionNameTable
{
public:
    bool Load(const FString& Path, FString& Error);

    // Bot: Empty when no motion has that id.
    FString Find(int32 GlobalMotionId) const;

private:
    TMap<int32, FString> NameById;
};

