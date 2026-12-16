#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Pose/FFXPoseRetargeter.h"

class UIKRetargeter;
class USkeletalMesh;
struct FPoseContext;
struct FReferenceSkeleton;

// Bot: Puts a source mesh's local pose on a target mesh's FPoseContext: retargeted live when a retargeter is
// given, else copied in component space onto the target bones that share a source bone's name. An unfit
// pair or an invalid pose holds the ref pose, each logged once until ResetWarnings. One per target mesh.
class FFXBRIDGE_API FFFXTargetPoseWriter
{
public:
    // Bot: The anim update's time, consumed by the next retargeted write.
    void Advance(float DeltaSeconds) { PendingDeltaTime += DeltaSeconds; }

    // Bot: Any thread. False while SourceMesh's pose cannot go on TargetMesh.
    bool EnsureReady(const USkeletalMesh* InSourceMesh, const USkeletalMesh* InTargetMesh, const UIKRetargeter* InRetargeter);

    // Bot: Any thread, after EnsureReady passed. False when the pose is invalid and the ref pose holds instead.
    bool Write(const TArray<FTransform>& SourceLocalPose, FPoseContext& Output);

    void ResetWarnings();

private:
    bool MapBonesByName();
    bool IsPoseValid(const TCHAR* Stage, const TArray<FTransform>& Pose, const FReferenceSkeleton& PoseSkeleton, FPoseContext& Output);
    bool RetargetOnto(FPoseContext& Output);
    void CopyByName(FPoseContext& Output) const;

    // Bot: AsGiven takes a bone's scale from its pose; OnRest multiplies that onto the scale it rests at.
    enum class EBoneScale : uint8 { AsGiven, OnRest };

    // Bot: Places each target bone that PoseOf gives a component-space transform; the rest keep their local rest pose.
    static void PlaceBones(FPoseContext& Output, EBoneScale Scale, TFunctionRef<const FTransform*(int32 MeshBone)> PoseOf);

    const USkeletalMesh* SourceMesh = nullptr;
    const USkeletalMesh* TargetMesh = nullptr;
    const UIKRetargeter* Retargeter = nullptr;

    FFFXPoseRetargeter PoseRetargeter;
    TArray<FTransform> SourceGlobalPose;

    // Bot: Per target mesh bone, the same-named source bone or INDEX_NONE; built for MappedTarget.
    TArray<int32> SourceBoneByTargetBone;
    const USkeletalMesh* MappedTarget = nullptr;
    const USkeletalMesh* MappedSource = nullptr;

    float PendingDeltaTime = 0.0f;
    bool bWarnedNotReady = false;
    bool bWarnedInvalidPose = false;
};
