#include "ActorReplacement/FFXMetaHumanPointsComponent.h"

#include "ActorReplacement/FFXPointMarkerComponent.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXMetaHumanPointsComponent)

namespace
{
    FFFXMetaHumanPoint Standard(EFFXModelPoint Point, EFFXMetaHumanMesh Mesh, const TCHAR* Bone,
                                EFFXMetaHumanPointFit Fit = EFFXMetaHumanPointFit::OnBone, const FVector& Offset = FVector::ZeroVector)
    {
        FFFXMetaHumanPoint Out;
        Out.Point  = Point;
        Out.Mesh   = Mesh;
        Out.Bone   = Bone;
        Out.Fit    = Fit;
        Out.Offset = Offset;
        return Out;
    }

    FTransform RefPose(const USkeletalMesh& Asset, int32 Bone)
    {
        return FAnimationRuntime::GetComponentSpaceTransformRefPose(Asset.GetRefSkeleton(), Bone);
    }

    // Bot: Where the fit puts the point in the mesh's reference pose, before its offset.
    FTransform Fitted(EFFXMetaHumanPointFit Fit, const USkeletalMesh& Asset, const FTransform& Bone)
    {
        const FBox Bounds = Asset.GetImportedBounds().GetBox();
        switch (Fit)
        {
            case EFFXMetaHumanPointFit::TopOfMesh:
                return FTransform(Bone.GetRotation(), FVector(Bone.GetLocation().X, Bone.GetLocation().Y, Bounds.Max.Z));
            case EFFXMetaHumanPointFit::BottomOfMesh:
                return FTransform(Bone.GetRotation(), FVector(Bone.GetLocation().X, Bone.GetLocation().Y, Bounds.Min.Z));
            default:
                return Bone;
        }
    }
}

UFFXMetaHumanPointsComponent::UFFXMetaHumanPointsComponent()
{
    using enum EFFXModelPoint;
    using enum EFFXMetaHumanPointFit;
    constexpr EFFXMetaHumanMesh OnBody = EFFXMetaHumanMesh::Body;
    constexpr EFFXMetaHumanMesh OnFace = EFFXMetaHumanMesh::Face;
    Points =
    {
        Standard(Root,          OnBody, TEXT("root")),
        Standard(Head,          OnFace, TEXT("head"), TopOfMesh),
        Standard(Face,          OnFace, TEXT("FACIAL_C_Nose")),
        Standard(Chest,         OnBody, TEXT("spine_05")),
        Standard(LeftHand,      OnBody, TEXT("hand_l")),
        Standard(RightHand,     OnBody, TEXT("weapon_r")),
        Standard(Waist,         OnBody, TEXT("pelvis")),
        Standard(LeftFoot,      OnBody, TEXT("foot_l"), BottomOfMesh),
        Standard(RightFoot,     OnBody, TEXT("foot_r"), BottomOfMesh),
        Standard(HeadPivot,     OnFace, TEXT("head")),
        Standard(RightEye,      OnFace, TEXT("FACIAL_R_Eye")),
        Standard(LeftEye,       OnFace, TEXT("FACIAL_L_Eye")),
        Standard(HeadInner,     OnFace, TEXT("head"), OnBone, FVector(0.0, 0.0, 5.0)),
        Standard(WeaponHand,    OnBody, TEXT("weapon_r")),
        Standard(Armor,         OnBody, TEXT("armor_l")),
        Standard(BattleEffect,  OnBody, TEXT("spine_03")),
        Standard(RightShoulder, OnBody, TEXT("upperarm_r")),
        Standard(LeftShoulder,  OnBody, TEXT("upperarm_l")),
    };
}

void UFFXMetaHumanPointsComponent::OnRegister()
{
    Super::OnRegister();

    USkeletalMeshComponent* Body = FindMesh(BodyMesh);
    USkeletalMeshComponent* Face = FindMesh(FaceMesh);

    TArray<FString> Problems;
    for (const FFFXMetaHumanPoint& Spec : Points)
    {
        USkeletalMeshComponent* Mesh = Spec.Mesh == EFFXMetaHumanMesh::Body ? Body : Face;
        if (!Mesh) continue;

        FString Problem;
        if (!Give(Spec, *Mesh, Problem))
        {
            Problems.Add(FString::Printf(TEXT("%s (%s)"), *FFXPointSockets::ForPoint(Spec.Point).ToString(), *Problem));
        }
    }
    if (!Problems.IsEmpty()) ReportOnce(FString::Join(Problems, TEXT(", ")));
}

bool UFFXMetaHumanPointsComponent::Give(const FFFXMetaHumanPoint& Spec, USkeletalMeshComponent& Mesh, FString& OutProblem)
{
    const FName Name = FFXPointSockets::ForPoint(Spec.Point);
    USceneComponent* Point = FindObjectFast<USceneComponent>(this, Name);
    if (!Spec.bGive)
    {
        if (Point) Point->DestroyComponent();
        return true;
    }

    const USkeletalMesh& Asset = *Mesh.GetSkeletalMeshAsset();
    const int32 BoneIndex = Asset.GetRefSkeleton().FindBoneIndex(Spec.Bone);
    // Bot: A body holds a weapon only on its weapon bone, the one the FFX Pose node moves, and wears armor only on its armor
    // bone; without one it has no such point.
    const bool bOnOwnBone = Spec.Point == EFFXModelPoint::WeaponHand || Spec.Point == EFFXModelPoint::Armor;
    if (BoneIndex == INDEX_NONE && bOnOwnBone) return true;
    if (BoneIndex == INDEX_NONE)
    {
        OutProblem = FString::Printf(TEXT("%s has no %s bone"), *Asset.GetName(), *Spec.Bone.ToString());
        return false;
    }
    const FTransform Bone = RefPose(Asset, BoneIndex);
    FTransform InMesh = Fitted(Spec.Fit, Asset, Bone);
    InMesh.AddToTranslation(Spec.Offset);

    if (!Point) Point = MakePoint(Name);
    if (Point->IsRegistered()) Point->AttachToComponent(&Mesh, FAttachmentTransformRules::KeepRelativeTransform, Spec.Bone);
    else Point->SetupAttachment(&Mesh, Spec.Bone);
    Point->SetRelativeTransform(InMesh.GetRelativeTransform(Bone));
    if (!Point->IsRegistered()) Point->RegisterComponent();
    return true;
}

// Bot: Points are this component's subobjects, carried over when a construction script rerun remakes it; in the editor
// they are markers, to be seen.
USceneComponent* UFFXMetaHumanPointsComponent::MakePoint(FName Name)
{
    if (GetWorld()->IsGameWorld()) return NewObject<USceneComponent>(this, Name, RF_Transient);
    return NewObject<UFFXPointMarkerComponent>(this, Name, RF_Transient);
}

USkeletalMeshComponent* UFFXMetaHumanPointsComponent::FindMesh(FName Name) const
{
    TInlineComponentArray<USkeletalMeshComponent*> Meshes(GetOwner());
    for (USkeletalMeshComponent* Mesh : Meshes)
    {
        if (Mesh->GetFName() == Name && Mesh->GetSkeletalMeshAsset()) return Mesh;
    }
    ReportOnce(FString::Printf(TEXT("the points on %s (no skeletal mesh component of that name shows a mesh)"), *Name.ToString()));
    return nullptr;
}

void UFFXMetaHumanPointsComponent::ReportOnce(const FString& Problem) const
{
    static TSet<FString> Reported;
    const FString Key = GetNameSafe(GetOwner()->GetClass()) + Problem;
    bool bReported = false;
    Reported.Add(Key, &bReported);
    if (bReported) return;

    UE_LOG(LogTemp, Error, TEXT("[ffx-points] %s: FFX Meta Human Points can't give %s; those points stay at FFX's"),
           *GetNameSafe(GetOwner()->GetClass()), *Problem);
}
