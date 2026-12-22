#pragma once

#include "CoreMinimal.h"
#include "glTFRuntimeParser.h"

struct FFFXCharacterSource;
struct FFFXClothModel;
struct FFFXMeshSegment;
struct FFFXSkeletonJoint;
struct FReferenceSkeleton;

// Bot: FFX's own segments as the LOD of a runtime skeletal mesh on a character source's skeleton, so the source's poses
// play on it bone for bone, plus the bones its cloth moves. One section per segment, in Segments' order. Any thread:
// SourceSkeleton is the source mesh's reference skeleton, copied on the game thread.
namespace FFXRealizedMeshBuilder
{
    bool Prepare(const TArray<FFFXMeshSegment>& Segments, const TArray<FFFXSkeletonJoint>& FfxJoints, const FFFXCharacterSource& Source,
                 const FReferenceSkeleton& SourceSkeleton, FglTFRuntimeMeshLOD& OutLOD, FFFXClothModel& OutCloth, FString& Error);
}
