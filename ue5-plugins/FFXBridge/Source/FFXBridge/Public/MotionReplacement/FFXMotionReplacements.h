#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"

class UAnimSequence;

// Bot: The animation that plays in place of each FFX motion, from the motion sets of the project and the listed mods:
// a row for the motion's room wins over one for every room, then the highest-priority mod's. Gathering logs each row it can't use, and each motion whose winner changed.
class FFXBRIDGE_API FFXMotionReplacements
{
public:
    void Gather();

    // Bot: For a motion of the bank FFX plays it from; null when FFX's own motion plays.
    TSoftObjectPtr<UAnimSequence> Find(int32 MotionId, const FString& BankKey) const;

private:
    using FMotionInRoom = TPair<int32, int32>;

    // Bot: By motion id and room, FFXMotionKey::NoRoom for every room.
    TMap<FMotionInRoom, TSoftObjectPtr<UAnimSequence>> AnimationByMotion;
};
