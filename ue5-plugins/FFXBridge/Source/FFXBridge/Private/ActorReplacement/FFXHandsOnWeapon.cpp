#include "ActorReplacement/FFXHandsOnWeapon.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXFfxWeaponGrips.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidSkeletonProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
    FTransform Unscaled(const FTransform& Transform)
    {
        return FTransform(Transform.GetRotation(), Transform.GetLocation());
    }

    float Holding(double Distance)
    {
        return 1.0f - FMath::Clamp(float((Distance - FFFXHandsOnWeapon::GripDistance) / (FFFXHandsOnWeapon::ReleaseDistance - FFFXHandsOnWeapon::GripDistance)), 0.0f, 1.0f);
    }

    // Bot: Whether Component hangs from Mesh, directly or through components attached to it, and from which bone.
    bool RidesBoneOf(const USceneComponent& Component, const USkeletalMeshComponent& Mesh, FName& OutBone)
    {
        const USceneComponent* Child = &Component;
        for (const USceneComponent* Parent = Component.GetAttachParent(); Parent; Child = Parent, Parent = Parent->GetAttachParent())
        {
            if (Parent != &Mesh) continue;
            OutBone = Mesh.GetSocketBoneName(Child->GetAttachSocketName());
            return true;
        }
        return false;
    }

    // Bot: The longest side of the bounds; FFX holds a weapon by its grip, so the shaft runs through that, whatever a
    // curved blade does to the bounds' centre.
    FVector LongestSide(const FBox& Bounds)
    {
        const FVector Extent = Bounds.GetExtent();
        int32 Long = 0;
        for (int32 Axis = 1; Axis < 3; ++Axis) if (Extent[Axis] > Extent[Long]) Long = Axis;

        FVector Side = FVector::ZeroVector;
        Side[Long] = 1.0;
        return Side;
    }
}

const FFFXGripTargets& FFFXHandsOnWeapon::Update(USkeletalMeshComponent& Mesh, float DeltaSeconds)
{
    FHeld Held;
    if (FindHeld(Mesh, Held)) Hold(Mesh, Held, DeltaSeconds);
    else Release(DeltaSeconds);
    return Targets;
}

bool FFFXHandsOnWeapon::FindHeld(USkeletalMeshComponent& Mesh, FHeld& Out) const
{
    const UWorld* World = Mesh.GetWorld();
    Out.Hub = World ? World->GetSubsystem<UFFXActorHub>() : nullptr;
    UFFXFfxWeaponGrips* Grips = World ? World->GetSubsystem<UFFXFfxWeaponGrips>() : nullptr;
    if (!Out.Hub || !Grips) return false;

    Out.Holder = Out.Hub->GetBoundActor(Mesh.GetOwner());
    if (!Out.Holder.IsSet() || !Out.Hub->TryGetPlacement(Out.Holder, Out.HolderPlacement)) return false;

    for (const FFFXActorHandle& Attached : Out.Hub->GetAttachedActors(Out.Holder))
    {
        if (!Out.Hub->TryGetPlacement(Attached, Out.WeaponPlacement)) continue;
        if (Out.WeaponPlacement.AttachedToPoint != EFFXModelPoint::WeaponHand) continue;

        for (AActor* Weapon : Out.Hub->GetReplacingActors(Attached))
        {
            FName Bone;
            if (!RidesBoneOf(*Weapon->GetRootComponent(), Mesh, Bone)) continue;
            // Bot: A weapon worn on another bone moves with that bone; turning the hand to it would chase its own pose.
            if (Bone != FFXGripBones::WeaponArm().Hand) return false;

            const TOptional<FTransform> FfxGrip = Grips->Find(Attached);
            if (!FfxGrip) return false;

            Out.Weapon  = Weapon;
            Out.FfxGrip = *FfxGrip;
            return true;
        }
    }
    return false;
}

void FFFXHandsOnWeapon::Hold(USkeletalMeshComponent& Mesh, const FHeld& Held, float DeltaSeconds)
{
    const int32 HandIndex = Mesh.GetBoneIndex(FFXGripBones::WeaponArm().Hand);
    if (HandIndex == INDEX_NONE || !FfxHold.Sample(*Held.Hub, Held.WeaponPlacement, Held.HolderPlacement.Transform.GetScale3D().X))
    {
        Release(DeltaSeconds);
        return;
    }
    FfxHold.SetGrip(Held.FfxGrip);

    // Bot: The attach point as it sits in the hand bone now; FFX's weapon space is the grip's.
    const AActor& Weapon = *Held.Weapon;
    const FTransform AttachPoint = FFXPointSockets::AttachPointOf(Weapon, Weapon.GetActorScale3D());
    const FTransform Grip       = AttachPoint * Unscaled(Weapon.GetActorTransform());
    const FTransform GripInHand = Grip.GetRelativeTransform(Unscaled(Mesh.GetBoneTransform(HandIndex)));

    // Bot: The pose is in the mesh's component space as the holder stands this frame, its centimetres the mesh's scale apart.
    const FTransform& HolderFfx = Held.HolderPlacement.Transform;
    const FTransform MeshThisFrame = Mesh.GetComponentTransform().GetRelativeTransform(Mesh.GetOwner()->GetActorTransform()) * HolderFfx;
    const double MeshScale = MeshThisFrame.GetScale3D().X;
    const FQuat FfxWeapon = HolderFfx.GetRotation() * FfxHold.GetRotation();
    Targets.WeaponHandRotation = (MeshThisFrame.GetRotation().Inverse() * FfxWeapon * GripInHand.GetRotation().Inverse()).Rotator();
    Targets.WeaponHandAlpha    = FMath::FInterpConstantTo(Targets.WeaponHandAlpha, 1.0f, DeltaSeconds, BlendRate);

    float OffHandHold = 0.0f;
    if (const FFFXPalmFit* Left = PrepareOffHand(Held, Mesh))
    {
        MeasureShape(Weapon, AttachPoint);
        const FFFXPalm FfxLeft = Left->GetFfx().InGrip(FfxHold);

        FTransform LeftInWeapon = Left->Fit(FfxLeft, MeshScale, Shaft);
        FFFXPointSocket Marked;
        if (FFXPointSockets::FindPoint({ Held.Weapon }, FFXPointSockets::OffHandGrip, Marked))
        {
            const FVector Spot = Marked.GetWorldTransform().GetRelativeTransform(Grip).GetLocation();
            LeftInWeapon.AddToTranslation(Spot - Left->MeshKnuckles(LeftInWeapon, MeshScale));
        }

        const FTransform OffHandTransform = LeftInWeapon * GripInHand;
        Targets.OffHandInWeaponHand = FTransform(OffHandTransform.GetRotation(), OffHandTransform.GetLocation() / MeshScale);
        Targets.ShaftInWeaponHand   = GripInHand.GetRotation().RotateVector(Shaft);
        OffHandHold = Holding(FMath::Sqrt(Bounds.ComputeSquaredDistanceToPoint(FfxLeft.Knuckles())));
    }
    Targets.OffHandAlpha = FMath::FInterpConstantTo(Targets.OffHandAlpha, OffHandHold, DeltaSeconds, BlendRate);
}

void FFFXHandsOnWeapon::Release(float DeltaSeconds)
{
    Targets.WeaponHandAlpha = FMath::FInterpConstantTo(Targets.WeaponHandAlpha, 0.0f, DeltaSeconds, BlendRate);
    Targets.OffHandAlpha    = FMath::FInterpConstantTo(Targets.OffHandAlpha, 0.0f, DeltaSeconds, BlendRate);
}

const FFFXPalmFit* FFFXHandsOnWeapon::PrepareOffHand(const FHeld& Held, const USkeletalMeshComponent& Mesh)
{
    const USkeletalMesh* Asset = Mesh.GetSkeletalMeshAsset();
    if (!Asset) return nullptr;
    if (OffHandMesh.Get() != Asset || OffHandModel != Held.Holder.ModelId)
    {
        OffHandMesh  = Asset;
        OffHandModel = Held.Holder.ModelId;
        OffHand.Reset();

        FString Error = TEXT("FFX's holder has no humanoid skeleton to fit its off hand to");
        if (const TSharedPtr<const FFFXCharacterSource> Source = Held.Hub->GetCharacterSource(OffHandModel, *GetDefault<UFFXHumanoidSkeletonProfile>()))
        {
            OffHand = FFFXPalmFit::Make(*Source, *Asset, FFXGripBones::OffArm(), Error);
        }
        if (!OffHand && Error != LastOffHandFailure)
        {
            LastOffHandFailure = Error;
            UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s: %s; its off hand stays off the weapon"), *GetNameSafe(Mesh.GetOwner()), *Error);
        }
    }
    return OffHand && OffHand->GetFfx().FitsPose(FfxHold.GetPose()) ? &*OffHand : nullptr;
}

void FFFXHandsOnWeapon::MeasureShape(const AActor& Weapon, const FTransform& AttachPoint)
{
    const FBox Local = Weapon.CalculateComponentsBoundingBoxInLocalSpace(true);
    const FVector Scale = Weapon.GetActorScale3D();
    Bounds = FBox(Local.Min * Scale, Local.Max * Scale).InverseTransformBy(AttachPoint);
    Shaft  = LongestSide(Bounds);
}
