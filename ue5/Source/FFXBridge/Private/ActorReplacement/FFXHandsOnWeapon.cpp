#include "ActorReplacement/FFXHandsOnWeapon.h"

#include "ActorReplacement/FFXActorPoses.h"
#include "ActorReplacement/FFXPartyHolds.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

namespace
{
    FTransform Unscaled(const FTransform& Transform)
    {
        return FTransform(Transform.GetRotation(), Transform.GetLocation());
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

const FFFXGripTargets& FFFXHandsOnWeapon::Update(const UAnimInstance& AnimInstance, USkeletalMeshComponent& Mesh, float DeltaSeconds)
{
    FHeld Held;
    if (FindHeld(Mesh, Held)) Hold(AnimInstance, Mesh, Held, DeltaSeconds);
    else Release(DeltaSeconds);
    return Targets;
}

bool FFFXHandsOnWeapon::FindHeld(USkeletalMeshComponent& Mesh, FHeld& Out)
{
    const UWorld* World = Mesh.GetWorld();
    const UFFXActorSubsystem* Actors = World ? World->GetSubsystem<UFFXActorSubsystem>() : nullptr;
    Out.Poses = World ? World->GetSubsystem<UFFXActorPoses>() : nullptr;
    if (!Actors || !Out.Poses) return false;

    Out.Holder = Actors->GetActorOf(Mesh.GetOwner());
    if (!Out.Holder || !Out.Holder->TryGetPlacement(Out.HolderPlacement)) return false;

    for (const UFFXActor* Held : Out.Holder->GetHeldActors())
    {
        if (!Held->TryGetPlacement(Out.WeaponPlacement)) continue;
        if (Out.WeaponPlacement.AttachedToPoint != EFFXModelPoint::WeaponHand) continue;

        Out.Hold = FFXPartyHolds::Find(Out.Holder->GetModelId());
        if (!Out.Hold)
        {
            bool bReported = false;
            ReportedHolders.Add(Out.Holder->GetModelId(), &bReported);
            if (!bReported) UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s holds a weapon, but only FFX's party members have a hold; its off hand leaves it be"),
                                   *Out.Holder->GetModel());
            return false;
        }
        // Bot: A worn weapon moves with the arm it is worn on; the hands have nothing to hold.
        if (Out.Hold->Style == EFFXHoldStyle::Worn) return false;

        for (AActor* Weapon : Held->GetModReplacements())
        {
            const USceneComponent& Root = *Weapon->GetRootComponent();
            if (!Root.GetAttachParent() || Root.GetAttachParent()->GetOwner() != Mesh.GetOwner()) continue;
            const USceneComponent* On = &Root;
            while (On && On->GetAttachParent() != &Mesh) On = On->GetAttachParent();

            const FName WeaponBone = FFXGripBones::WeaponBone();
            const FReferenceSkeleton& Bones = Mesh.GetSkeletalMeshAsset()->GetRefSkeleton();
            const int32 WeaponIndex = Bones.FindBoneIndex(WeaponBone);
            FString Failure;
            if (WeaponIndex == INDEX_NONE || Bones.GetParentIndex(WeaponIndex) != Bones.FindBoneIndex(FFXGripBones::WeaponArm().Hand))
            {
                Failure = FString::Printf(TEXT("%s has no %s bone right under %s"), *Mesh.GetSkeletalMeshAsset()->GetName(), *WeaponBone.ToString(),
                                          *FFXGripBones::WeaponArm().Hand.ToString());
            }
            else if (!On || Mesh.GetSocketBoneName(On->GetAttachSocketName()) != WeaponBone)
            {
                Failure = FString::Printf(TEXT("%s holds its weapon on %s, not on %s's %s"), *GetNameSafe(Mesh.GetOwner()),
                                          *GetNameSafe(Root.GetAttachParent()), *Mesh.GetName(), *WeaponBone.ToString());
            }
            if (!Failure.IsEmpty())
            {
                if (Failure != WeaponBoneFailure) UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s; its off hand leaves the weapon be"), *Failure);
                WeaponBoneFailure = Failure;
                return false;
            }
            const FTransform PointWorld = Root.GetAttachParent()->GetSocketTransform(Root.GetAttachSocketName());
            Out.PointOnWeaponBone = Unscaled(PointWorld).GetRelativeTransform(Unscaled(Mesh.GetSocketTransform(WeaponBone)));
            Out.Weapon = Weapon;
            return true;
        }
    }
    return false;
}

void FFFXHandsOnWeapon::Hold(const UAnimInstance& AnimInstance, USkeletalMeshComponent& Mesh, const FHeld& Held, float DeltaSeconds)
{
    if (!PrepareHands(Held, AnimInstance, Mesh) || !FfxHold.Sample(*Held.Poses, Held.WeaponPlacement, Held.HolderPlacement.Transform.GetScale3D().X)
        || !Hands.Right->FitsPose(FfxHold.GetPose()) || !Hands.Left->GetFfx().FitsPose(FfxHold.GetPose()))
    {
        Release(DeltaSeconds);
        return;
    }
    FfxHold.SetGrip(Held.Hold->GetGripOnWeapon());
    const FFFXPalmFit& Right = Hands.Right->GetPalmFit();
    const FFFXPalmFit& Left  = *Hands.Left;

    // Bot: The pose is in the mesh's component space as the holder stands this frame, its centimetres the mesh's scale apart.
    const FTransform& HolderFfx = Held.HolderPlacement.Transform;
    const FTransform MeshThisFrame = Mesh.GetComponentTransform().GetRelativeTransform(Mesh.GetOwner()->GetActorTransform()) * HolderFfx;
    const double MeshScale = MeshThisFrame.GetScale3D().X;

    const AActor& Weapon = *Held.Weapon;
    MeasureShape(Weapon);

    const FFXGripBones::FArm& Arm = FFXGripBones::WeaponArm();
    const FVector Shoulder = Mesh.GetBoneLocation(Arm.UpperArm), Elbow = Mesh.GetBoneLocation(Arm.LowerArm), Wrist = Mesh.GetBoneLocation(Arm.Hand);
    const double ArmLength = FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Wrist);
    const double ArmRatio  = ArmLength / Right.GetFfx().ArmLength(FfxHold);

    const FFFXPalm FfxLeft = Left.GetFfx().InGrip(FfxHold);
    FTransform LeftInWeapon = Left.Fit(FfxLeft, MeshScale, Shaft, ArmRatio);
    FFFXPointSocket Marked;
    Targets.OffHandSlideBack = Targets.OffHandSlideAhead = 0.0;
    if (FFXPointSockets::FindPoint({ Held.Weapon }, FFXPointSockets::OffHandGrip, Marked))
    {
        const FTransform Grip = Unscaled(Weapon.GetActorTransform());
        const FVector Spot = Marked.GetWorldTransform().GetRelativeTransform(Grip).GetLocation();
        LeftInWeapon.AddToTranslation(Spot - Left.MeshKnuckles(LeftInWeapon, MeshScale));
    }
    else
    {
        // Bot: The off hand stays on the weapon, half a palm in from its ends, and a palm clear of the weapon hand's
        // grip on its own side of it.
        const FVector GripInWeapon = Hands.Right->OffGrip(FfxHold.GetPose(), ArmLength / MeshScale).Inverse().GetLocation() * MeshScale;
        const double Palm = Right.GetMeshPalm().Length() * MeshScale;
        const double Knuckles = Left.MeshKnuckles(LeftInWeapon, MeshScale) | Shaft, Fist = GripInWeapon | Shaft;
        const double Low = FMath::Min(Bounds.Min | Shaft, Bounds.Max | Shaft) + Palm / 2, High = FMath::Max(Bounds.Min | Shaft, Bounds.Max | Shaft) - Palm / 2;
        const double From = Knuckles >= Fist ? FMath::Max(Fist + Palm, Low) : Low;
        const double To   = Knuckles >= Fist ? High : FMath::Min(Fist - Palm, High);
        Targets.OffHandSlideBack  = FMath::Min(From - Knuckles, 0.0) / MeshScale;
        Targets.OffHandSlideAhead = FMath::Max(To - Knuckles, 0.0) / MeshScale;
    }

    const FTransform OffHand = LeftInWeapon * Held.PointOnWeaponBone;
    Targets.OffHandInWeaponBone = FTransform(OffHand.GetRotation(), OffHand.GetLocation() / MeshScale);
    Targets.ShaftInWeaponBone   = Held.PointOnWeaponBone.GetRotation().RotateVector(Shaft);

    const double FromWeapon = FMath::Sqrt(Bounds.ComputeSquaredDistanceToPoint(FfxLeft.Knuckles()));
    const float OffHandHold = 1.0f - float(FMath::SmoothStep(double(GripDistance), double(FreeDistance), FromWeapon));
    Targets.OffHandAlpha = FMath::FInterpConstantTo(Targets.OffHandAlpha, OffHandHold, DeltaSeconds, BlendRate);
}

void FFFXHandsOnWeapon::Release(float DeltaSeconds)
{
    Targets.OffHandAlpha = FMath::FInterpConstantTo(Targets.OffHandAlpha, 0.0f, DeltaSeconds, BlendRate);
}

bool FFFXHandsOnWeapon::PrepareHands(const FHeld& Held, const UAnimInstance& AnimInstance, const USkeletalMeshComponent& Mesh)
{
    const USkeletalMesh* Asset = Mesh.GetSkeletalMeshAsset();
    const FFFXAnimNode_Pose* PoseNode = FFFXAnimNode_Pose::FindIn(AnimInstance);
    const UIKRetargeter* Retargeter = PoseNode ? PoseNode->Retargeter.Get() : nullptr;
    if (Hands.Mesh.Get() == Asset && Hands.Model == Held.Holder->GetModelId() && Hands.Retargeter.Get() == Retargeter) return Hands.Right && Hands.Left;

    // Bot: FFX's hands are read in the skeleton the FFX Pose node retargets from. UFFXActorPoses logs why it has no source yet;
    // asked again next frame, as FFX may yet send the model's skeleton.
    const UFFXSkeletonProfile* Profile = PoseNode && PoseNode->SourceSkeleton ? PoseNode->SourceSkeleton.GetDefaultObject() : nullptr;
    const TSharedPtr<const FFFXCharacterSource> Source = Profile ? Held.Poses->GetCharacterSource(Held.Holder->GetModelId(), *Profile, PoseNode->ReferenceStance) : nullptr;
    if (Profile && !Source) return false;

    Hands.Mesh       = Asset;
    Hands.Model      = Held.Holder->GetModelId();
    Hands.Retargeter = Retargeter;
    Hands.Right.Reset();
    Hands.Left.Reset();
    FString Error;
    if (Source)
    {
        Hands.Right = FFFXRightHandHold::Make(*Source, *Asset, Retargeter, Error);
        if (Hands.Right) Hands.Left = FFFXPalmFit::Make(*Source, *Asset, Retargeter, FFXGripBones::OffArm(), Error);
        else if (Error.IsEmpty()) Error = FString::Printf(TEXT("%s has no right-hand point"), *Held.Holder->GetModel());
    }
    else if (PoseNode) Error = FString::Printf(TEXT("%s's FFX Pose node has no Source Skeleton"), *GetNameSafe(AnimInstance.GetClass()));
    else Error = FString::Printf(TEXT("%s has no FFX Pose node, whose retargeter the hands follow"), *GetNameSafe(AnimInstance.GetClass()));

    if (!Error.IsEmpty() && Error != Hands.LastFailure)
    {
        Hands.LastFailure = Error;
        UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s: %s; its off hand leaves the weapon be"), *GetNameSafe(Mesh.GetOwner()), *Error);
    }
    return Hands.Right && Hands.Left;
}

void FFFXHandsOnWeapon::MeasureShape(const AActor& Weapon)
{
    const FBox Local = Weapon.CalculateComponentsBoundingBoxInLocalSpace(true);
    const FVector Scale = Weapon.GetActorScale3D();
    Bounds = FBox(Local.Min * Scale, Local.Max * Scale);
    Shaft  = LongestSide(Bounds);
}
