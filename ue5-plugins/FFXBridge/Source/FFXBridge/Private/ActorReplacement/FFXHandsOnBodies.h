#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/HandsOn/FFXTouchTargets.h"

class USkeletalMesh;
class USkeletalMeshComponent;

// Bot: Works out, each frame on the game thread, where a mesh's palms go to touch the characters its own FFX actor
// touches in a room's motion while a field script holds the player; a hand that stands or walks by only comes close.
// FFX's palm is measured off the limbs of the FFX bodies near it, and the mesh's palm goes as far off the same limbs of
// their stand-ins; on a body FFX draws itself, it goes where FFX's palm is. It fades in as FFX's palm nears a body it
// faces, the back of a hand touching nothing. Two hands on each other each go half the way from where they were, so
// neither chases the other.
class FFFXHandsOnBodies
{
public:
    // Bot: Untouched as the mesh's bones last were.
    const FFFXTouchTargets& Update(const USkeletalMeshComponent& Mesh, const FFFXUntouchedArms& Untouched);

private:
    void FindTouches(const USkeletalMeshComponent& Mesh, const FFFXUntouchedArms& Untouched);
    bool MeasurePalms(const USkeletalMesh& Mesh);

    FFFXTouchTargets Targets;
    // Bot: How each palm faces in its hand bone's space.
    FQuat LeftFacing = FQuat::Identity;
    FQuat RightFacing = FQuat::Identity;
    TWeakObjectPtr<const USkeletalMesh> MeasuredMesh;
    bool bHasPalms = false;
};
