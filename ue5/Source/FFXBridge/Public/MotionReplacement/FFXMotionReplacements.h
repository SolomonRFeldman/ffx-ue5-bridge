#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"

class UAnimSequenceBase;

// Bot: The animation that plays in place of each FFX motion, from the motion sets of the project and the listed mods: the
// highest-priority mod's wins. Gathering logs each row it can't use, and each motion whose winner changed.
class FFXBRIDGE_API FFXMotionReplacements
{
public:
    void Gather();

    // Bot: Null when FFX's own motion plays.
    TSoftObjectPtr<UAnimSequenceBase> Find(int32 MotionId) const { return AnimationByMotion.FindRef(MotionId); }

private:
    TMap<int32, TSoftObjectPtr<UAnimSequenceBase>> AnimationByMotion;
};
