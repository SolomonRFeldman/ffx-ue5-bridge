#include "ActorReplacement/FFXHandsOnWeapon.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXActorPlacementComponent.h"
#include "ActorReplacement/FFXGripStandard.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPartyHolds.h"
#include "CharacterAnimation/Grip/FFXGripBones.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
    FTransform Unscaled(const FTransform& Transform)
    {
        return FTransform(Transform.GetRotation(), Transform.GetLocation());
    }

    float Fading(double Distance, double Full, double None)
    {
        return 1.0f - FMath::Clamp(float((Distance - Full) / (None - Full)), 0.0f, 1.0f);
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
    Out.Hub = World ? World->GetSubsystem<UFFXActorHub>() : nullptr;
    if (!Out.Hub) return false;

    Out.Holder = Out.Hub->GetBoundActor(Mesh.GetOwner());
    if (!Out.Holder.IsSet() || !Out.Hub->TryGetPlacement(Out.Holder, Out.HolderPlacement)) return false;

    for (const FFFXActorHandle& Attached : Out.Hub->GetAttachedActors(Out.Holder))
    {
        if (!Out.Hub->TryGetPlacement(Attached, Out.WeaponPlacement)) continue;
        if (Out.WeaponPlacement.AttachedToPoint != EFFXModelPoint::WeaponHand) continue;

        Out.Hold = FFXPartyHolds::Find(Out.Holder.ModelId);
        if (!Out.Hold)
        {
            bool bReported = false;
            ReportedHolders.Add(Out.Holder.ModelId, &bReported);
            if (!bReported) UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s holds a weapon, but only FFX's party members have a hold; its hands leave it be"),
                                   *FFXModelPath::Describe(Out.Holder.ModelId));
            return false;
        }
        // Bot: A worn weapon moves with the arm it is worn on; the hands have nothing to hold.
        if (Out.Hold->Style == EFFXHoldStyle::Worn) return false;

        for (AActor* Weapon : Out.Hub->GetReplacingActors(Attached))
        {
            const USceneComponent* Root = Weapon->GetRootComponent();
            FName Bone;
            if (!RidesBoneOf(*Root, Mesh, Bone)) continue;
            if (Bone != FFXGripBones::WeaponArm().Hand) return false;

            Out.WeaponPlacer = Weapon->FindComponentByClass<UFFXActorPlacementComponent>();
            if (!Out.WeaponPlacer) return false;

            Out.Weapon    = Weapon;
            Out.HandPoint = { Root->GetAttachParent(), Root->GetAttachSocketName() };
            return true;
        }
    }
    return false;
}

void FFFXHandsOnWeapon::Hold(const UAnimInstance& AnimInstance, USkeletalMeshComponent& Mesh, const FHeld& Held, float DeltaSeconds)
{
    const int32 HandIndex = Mesh.GetBoneIndex(FFXGripBones::WeaponArm().Hand);
    const FFFXPalmFit* Right = PrepareHand(WeaponHand, Held, AnimInstance, Mesh, FFXGripBones::WeaponArm());
    if (HandIndex == INDEX_NONE || !Right || !FfxHold.Sample(*Held.Hub, Held.WeaponPlacement, Held.HolderPlacement.Transform.GetScale3D().X)
        || !Right->GetFfx().FitsPose(FfxHold.GetPose()))
    {
        Release(DeltaSeconds);
        return;
    }
    FfxHold.SetGrip(Held.Hold->GetGripOnWeapon());

    // Bot: The pose is in the mesh's component space as the holder stands this frame, its centimetres the mesh's scale apart.
    const FTransform& HolderFfx = Held.HolderPlacement.Transform;
    const FTransform MeshThisFrame = Mesh.GetComponentTransform().GetRelativeTransform(Mesh.GetOwner()->GetActorTransform()) * HolderFfx;
    const double MeshScale = MeshThisFrame.GetScale3D().X;

    const AActor& Weapon = *Held.Weapon;
    const FTransform AttachPoint = FFXPointSockets::AttachPointOf(Weapon, Weapon.GetActorScale3D());
    MeasureShape(Weapon, AttachPoint);

    // Bot: FFX's weapon as it sits off FFX's grip, the spot on FFX's palm the retargeter carries onto the standard grip on
    // the mesh's. In a fist that spot is where FFX's weapon origin rests on its palm, so the origin lands on FFX_WeaponHand
    // and leaves it only when FFX slides or throws the weapon. Along the shaft the offset is sized from FFX's arm to the
    // mesh's, as the retargeter sizes FFX's reach; across it, from FFX's palm to the mesh's within one palm of the grip,
    // so the shaft sits in the mesh's fist as FFX's sits in FFX's, and by arm beyond, where the weapon has left the fist.
    const FFFXPalm FfxPalm = Right->GetFfx().InGrip(FfxHold);
    const FFXGripBones::FArm& Arm = FFXGripBones::WeaponArm();
    const FVector Shoulder = Mesh.GetBoneLocation(Arm.UpperArm), Elbow = Mesh.GetBoneLocation(Arm.LowerArm), Wrist = Mesh.GetBoneLocation(Arm.Hand);
    const double ArmRatio  = (FVector::Dist(Shoulder, Elbow) + FVector::Dist(Elbow, Wrist)) / Right->GetFfx().ArmLength(FfxHold);
    const double PalmRatio = Right->GetMeshPalm().Length() * MeshScale / FfxPalm.Length();
    FTransform FfxGrip = Right->OnFfxPalm(FFXGripStandard::GripInPalm);
    if (Held.Hold->FistOnFfxPalm) FfxGrip.SetLocation(*Held.Hold->FistOnFfxPalm);
    const FTransform FfxOffGrip = FfxPalm.Place(FfxGrip).Inverse();
    const FVector ShaftOffGrip = FfxOffGrip.GetRotation().RotateVector(Shaft);
    const FVector AlongShaft   = (FfxOffGrip.GetLocation() | ShaftOffGrip) * ShaftOffGrip;
    const FVector AcrossShaft  = FfxOffGrip.GetLocation() - AlongShaft;
    const double Across = AcrossShaft.Size(), InFist = FMath::Min(Across, FfxPalm.Length());
    const double SizedAcross = InFist * PalmRatio + (Across - InFist) * ArmRatio;
    const FTransform OffGrip(FfxOffGrip.GetRotation(), AlongShaft * ArmRatio + AcrossShaft.GetSafeNormal() * SizedAcross);
    if (HeldPlacer.Get() != Held.WeaponPlacer) LetGoOfPlacer();
    HeldPlacer = Held.WeaponPlacer;
    Held.WeaponPlacer->SetHeldOffset(OffGrip);

    // Bot: Where the weapon lies in the hand bone's space.
    const FTransform PointInHand = Unscaled(Held.HandPoint.GetWorldTransform()).GetRelativeTransform(Unscaled(Mesh.GetBoneTransform(HandIndex)));
    const FTransform GripInHand  = OffGrip * PointInHand;

    float OffHandHold = 0.0f;
    const FFFXPalmFit* Left = PrepareHand(OffHand, Held, AnimInstance, Mesh, FFXGripBones::OffArm());
    if (Left && Left->GetFfx().FitsPose(FfxHold.GetPose()))
    {
        const FFFXPalm FfxLeft = Left->GetFfx().InGrip(FfxHold);

        FTransform LeftInWeapon = Left->Fit(FfxLeft, MeshScale, Shaft, ArmRatio);
        FFFXPointSocket Marked;
        Targets.OffHandSlideBack = Targets.OffHandSlideAhead = 0.0;
        if (FFXPointSockets::FindPoint({ Held.Weapon }, FFXPointSockets::OffHandGrip, Marked))
        {
            const FTransform Grip = AttachPoint * Unscaled(Weapon.GetActorTransform());
            const FVector Spot = Marked.GetWorldTransform().GetRelativeTransform(Grip).GetLocation();
            LeftInWeapon.AddToTranslation(Spot - Left->MeshKnuckles(LeftInWeapon, MeshScale));
        }
        else
        {
            // Bot: The off hand stays on the weapon, half a palm in from its ends, and a palm clear of the weapon hand's
            // grip on its own side of it.
            const double Palm = Right->GetMeshPalm().Length() * MeshScale;
            const double Knuckles = Left->MeshKnuckles(LeftInWeapon, MeshScale) | Shaft, Fist = OffGrip.Inverse().GetLocation() | Shaft;
            const double Low = FMath::Min(Bounds.Min | Shaft, Bounds.Max | Shaft) + Palm / 2, High = FMath::Max(Bounds.Min | Shaft, Bounds.Max | Shaft) - Palm / 2;
            const double From = Knuckles >= Fist ? FMath::Max(Fist + Palm, Low) : Low;
            const double To   = Knuckles >= Fist ? High : FMath::Min(Fist - Palm, High);
            Targets.OffHandSlideBack  = FMath::Min(From - Knuckles, 0.0) / MeshScale;
            Targets.OffHandSlideAhead = FMath::Max(To - Knuckles, 0.0) / MeshScale;
        }

        const FTransform OffHandTransform = LeftInWeapon * GripInHand;
        Targets.OffHandInWeaponHand = FTransform(OffHandTransform.GetRotation(), OffHandTransform.GetLocation() / MeshScale);
        Targets.ShaftInWeaponHand   = GripInHand.GetRotation().RotateVector(Shaft);
        OffHandHold = Fading(FMath::Sqrt(Bounds.ComputeSquaredDistanceToPoint(FfxLeft.Knuckles())), GripDistance, ReleaseDistance);
    }
    Targets.OffHandAlpha = FMath::FInterpConstantTo(Targets.OffHandAlpha, OffHandHold, DeltaSeconds, BlendRate);
}

void FFFXHandsOnWeapon::Release(float DeltaSeconds)
{
    LetGoOfPlacer();
    Targets.OffHandAlpha = FMath::FInterpConstantTo(Targets.OffHandAlpha, 0.0f, DeltaSeconds, BlendRate);
}

void FFFXHandsOnWeapon::LetGoOfPlacer()
{
    if (UFFXActorPlacementComponent* Placer = HeldPlacer.Get()) Placer->SetHeldOffset(FTransform::Identity);
    HeldPlacer.Reset();
}

const FFFXPalmFit* FFFXHandsOnWeapon::PrepareHand(FHandFit& Hand, const FHeld& Held, const UAnimInstance& AnimInstance, const USkeletalMeshComponent& Mesh,
                                                  const FFXGripBones::FArm& Arm)
{
    const USkeletalMesh* Asset = Mesh.GetSkeletalMeshAsset();
    if (!Asset) return nullptr;
    const FFFXAnimNode_Pose* PoseNode = FFFXAnimNode_Pose::FindIn(AnimInstance);
    const UIKRetargeter* Retargeter = PoseNode ? PoseNode->Retargeter.Get() : nullptr;
    if (Hand.Mesh.Get() == Asset && Hand.Model == Held.Holder.ModelId && Hand.Retargeter.Get() == Retargeter) return Hand.Fit.GetPtrOrNull();

    // Bot: FFX's hand is read in the skeleton the FFX Pose node retargets from. The hub logs why it has no source yet;
    // asked again next frame, as FFX may yet send the model's skeleton.
    const UFFXSkeletonProfile* Profile = PoseNode && PoseNode->SourceSkeleton ? PoseNode->SourceSkeleton.GetDefaultObject() : nullptr;
    const TSharedPtr<const FFFXCharacterSource> Source = Profile ? Held.Hub->GetCharacterSource(Held.Holder.ModelId, *Profile) : nullptr;
    if (Profile && !Source) return nullptr;

    Hand.Mesh       = Asset;
    Hand.Model      = Held.Holder.ModelId;
    Hand.Retargeter = Retargeter;
    Hand.Fit.Reset();
    FString Error;
    if (Source) Hand.Fit = FFFXPalmFit::Make(*Source, *Asset, Retargeter, Arm, Error);
    else if (PoseNode) Error = FString::Printf(TEXT("%s's FFX Pose node has no Source Skeleton"), *GetNameSafe(AnimInstance.GetClass()));
    else Error = FString::Printf(TEXT("%s has no FFX Pose node, whose retargeter the hands follow"), *GetNameSafe(AnimInstance.GetClass()));
    if (!Hand.Fit && Error != Hand.LastFailure)
    {
        Hand.LastFailure = Error;
        UE_LOG(LogTemp, Error, TEXT("[weapon-grip] %s: %s; its %s hand leaves the weapon be"), *GetNameSafe(Mesh.GetOwner()), *Error, Arm.Side);
    }
    return Hand.Fit.GetPtrOrNull();
}

void FFFXHandsOnWeapon::MeasureShape(const AActor& Weapon, const FTransform& AttachPoint)
{
    const FBox Local = Weapon.CalculateComponentsBoundingBoxInLocalSpace(true);
    const FVector Scale = Weapon.GetActorScale3D();
    Bounds = FBox(Local.Min * Scale, Local.Max * Scale).InverseTransformBy(AttachPoint);
    Shaft  = LongestSide(Bounds);
}
