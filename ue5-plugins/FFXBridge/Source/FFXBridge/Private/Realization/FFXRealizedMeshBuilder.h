#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
struct FFFXCharacterSource;
struct FFFXClothModel;
struct FFFXMeshSegment;
struct FFFXSkeletonJoint;

// Bot: FFX's own segments as a runtime skeletal mesh on a character source's skeleton, so the source's poses play on
// it bone for bone, plus the bones its cloth moves. One section per segment, in Segments' order.
namespace FFXRealizedMeshBuilder
{
    USkeletalMesh* Build(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints,
                         const FFFXCharacterSource& Source, UObject* Outer, FFFXClothModel& OutCloth, FString& Error);
}
