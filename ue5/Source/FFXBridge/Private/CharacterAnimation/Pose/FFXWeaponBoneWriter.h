#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXRightHandHold.h"

class UIKRetargeter;
class USkeletalMesh;
struct FFFXCharacterSource;
struct FPoseContext;

// Bot: Puts a mesh's weapon_r, a bone the retargeter knows nothing of, where FFX's clip has its right-hand joint, in the
// pose the retargeter just wrote. A mesh without that bone, or whose hand doesn't fit FFX's (logged once), keeps it as written.
class FFFXWeaponBoneWriter
{
public:
    // Bot: Game thread, before the pose is evaluated; cheap while the mesh stays the same.
    void Prepare(const FFFXCharacterSource& Source, const USkeletalMesh& Mesh, const UIKRetargeter* Retargeter);

    // Bot: Any thread. FfxPose is FFX's joints in component space.
    void Write(const TArray<FTransform>& FfxPose, FPoseContext& Output) const;

private:
    TOptional<FFFXRightHandHold> Hold;
    TWeakObjectPtr<const USkeletalMesh> PreparedMesh;
    int32 LowerArm = INDEX_NONE;
    int32 Hand = INDEX_NONE;
    int32 Weapon = INDEX_NONE;
};
