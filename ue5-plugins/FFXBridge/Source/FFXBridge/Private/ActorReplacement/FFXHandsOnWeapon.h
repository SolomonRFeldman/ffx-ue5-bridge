#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXPalmFit.h"
#include "ActorReplacement/FFXFfxHold.h"
#include "CharacterAnimation/Grip/FFXGripTargets.h"

class AActor;
class UFFXActorHub;
class UFFXFfxWeaponGrips;
class USkeletalMeshComponent;

// Bot: Works out, each frame on the game thread, how a mesh's hands take the weapon FFX puts in its character's weapon
// hand (FFFXGripTargets): the weapon hand turned so the weapon keeps FFX's angle, and the off hand where FFX's is on
// FFX's weapon, or on the weapon's FFX_OffHandGrip socket. Both come from the FFX pose the holder shows
// (FFFXFfxHold). The weapon hand fades in while the mesh holds the weapon, the off hand within GripDistance of it
// and out by ReleaseDistance, at BlendRate.
class FFFXHandsOnWeapon
{
public:
    static constexpr float GripDistance    = 12.0f;
    static constexpr float ReleaseDistance = 20.0f;
    static constexpr float BlendRate       = 8.0f;

    const FFFXGripTargets& Update(USkeletalMeshComponent& Mesh, float DeltaSeconds);

private:
    struct FHeld
    {
        UFFXActorHub* Hub = nullptr;
        FFFXActorHandle Holder;
        FFFXActorPlacementState HolderPlacement;
        FFFXActorPlacementState WeaponPlacement;
        AActor* Weapon = nullptr;
        FTransform FfxGrip;
    };

    // Bot: False while FFX puts no weapon in the character's weapon hand that this mesh holds.
    bool FindHeld(USkeletalMeshComponent& Mesh, FHeld& Out) const;
    void Hold(USkeletalMeshComponent& Mesh, const FHeld& Held, float DeltaSeconds);
    void Release(float DeltaSeconds);
    // Bot: The mesh's off hand fitted to FFX's; null, logged once, when it doesn't fit.
    const FFFXPalmFit* PrepareOffHand(const FHeld& Held, const USkeletalMeshComponent& Mesh);
    void MeasureShape(const AActor& Weapon, const FTransform& AttachPoint);

    FFFXFfxHold FfxHold;
    FFFXGripTargets Targets;

    TOptional<FFFXPalmFit> OffHand;
    TWeakObjectPtr<const USkeletalMesh> OffHandMesh;
    uint16 OffHandModel = 0;
    FString LastOffHandFailure;

    // Bot: The weapon's bounds in its attach point's space, and its longest side through it.
    FBox Bounds;
    FVector Shaft = FVector::ForwardVector;
};
