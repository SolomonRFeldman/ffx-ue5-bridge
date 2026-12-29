#include "Realization/FFXRealizedMeshComponent.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "AnimationRuntime.h"
#include "CharacterAnimation/Pose/FFXActorPoseSource.h"
#include "CharacterAnimation/Pose/FFXClipAnimInstance.h"
#include "CharacterAnimation/SkeletonProfiles/FFXVanillaSkeletonProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "FFXMirrorTexture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Realization/Cloth/FFXClothRig.h"
#include "Realization/FFXRealizationSubsystem.h"
#include "SceneCapture/FFXSceneTextureLibrary.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRealizedMeshComponent)

namespace
{
    // Bot: The mod reads a realized model back and publishes it within a few ticks of the request.
    constexpr int32 MeshWaitWarningTicks = 300;

    // Bot: Built by ue5-tools/content/generate_realized_model_materials.py.
    const TCHAR* SolidMaterialPath      = TEXT("/Game/Materials/M_FFXRealizedSolid.M_FFXRealizedSolid");
    const TCHAR* SeeThroughMaterialPath = TEXT("/Game/Materials/M_FFXRealizedSeeThrough.M_FFXRealizedSeeThrough");

    const FName FfxTextureParameter     = TEXT("FFXTexture");
    const FName AlphaThresholdParameter = TEXT("AlphaThreshold");
    const FName MaterialColourParameter = TEXT("MaterialColour");
    const FName BlendsParameter         = TEXT("Blends");

    FBox BoxOfBones(const TArray<FTransform>& Pose)
    {
        FBox Box(ForceInit);
        for (const FTransform& Bone : Pose) Box += Bone.GetTranslation();
        return Box;
    }

    double ReachPastBones(const USkeletalMesh& Mesh)
    {
        const FReferenceSkeleton& Skeleton = Mesh.GetRefSkeleton();
        TArray<FTransform> Rest;
        FAnimationRuntime::FillUpComponentSpaceTransforms(Skeleton, Skeleton.GetRefBonePose(), Rest);

        const FBox Bones = BoxOfBones(Rest), Surface = Mesh.GetBounds().GetBox();
        return FVector::Max3(Bones.Min - Surface.Min, Surface.Max - Bones.Max, FVector::ZeroVector).Size();
    }

    FName PatchParameter(int32 Patch, const TCHAR* Field) { return FName(FString::Printf(TEXT("Patch%d%s"), Patch + 1, Field)); }
}

UFFXRealizedMeshComponent::UFFXRealizedMeshComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

    // Bot: Cloth hangs from the weapon where its holder's posed hand puts it, and hands are posed before physics.
    PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UFFXRealizedMeshComponent::BeginPlay()
{
    Super::BeginPlay();

    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    FfxActor = Hub ? Hub->GetBoundActor(GetOwner()) : FFFXActorHandle();
    if (!FfxActor.IsSet())
    {
        UE_LOG(LogTemp, Error, TEXT("[realized] %s: not standing in for an FFX actor; place it through an FFX Stand-In"), *GetNameSafe(GetOwner()));
        return;
    }

    SolidMaterial      = LoadObject<UMaterialInterface>(nullptr, SolidMaterialPath);
    SeeThroughMaterial = LoadObject<UMaterialInterface>(nullptr, SeeThroughMaterialPath);
    if (!SolidMaterial || !SeeThroughMaterial)
    {
        UE_LOG(LogTemp, Error, TEXT("[realized] %s: no %s; run ue5-tools/generate-content.ps1"), *GetNameSafe(GetOwner()), SolidMaterial ? SeeThroughMaterialPath : SolidMaterialPath);
        return;
    }

    Realization = GetWorld()->GetSubsystem<UFFXRealizationSubsystem>();
    Realization->Realize(FfxActor.ModelId);
    SetComponentTickEnabled(true);
}

void UFFXRealizedMeshComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Realization) Realization->Unrealize(FfxActor.ModelId);
    Realization = nullptr;
    Super::EndPlay(Reason);
}

void UFFXRealizedMeshComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    if (ClothRig)
    {
        FFFXActorPlacementState Placement;
        const UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
        if (Hub) Hub->TryGetPlacement(FfxActor, Placement);
        ClothRig->SetScene(Hub ? Hub->GetTick() : 0, Placement.Cloth, Placement.AttachedTo.IsSet());
    }
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    // Bot: USkeletalMeshComponent turns ticking on by itself, even when BeginPlay refused to realize.
    if (!Realization) return;

    const FFFXRealizedMesh* Realized = Realization->FindMesh(FfxActor.ModelId);
    if (!Realized)
    {
        // Bot: A mesh already shown goes at a room's end, a few seconds before the actors do.
        if (!GetSkeletalMeshAsset() && ++TicksWithoutMesh == MeshWaitWarningTicks)
        {
            UE_LOG(LogTemp, Warning, TEXT("[realized] %s: no mesh for %s after %d ticks; earlier [realized] or [actor-hub] errors say why"),
                   *GetNameSafe(GetOwner()), *FFXModelPath::Describe(FfxActor.ModelId), TicksWithoutMesh);
        }
        return;
    }

    if (Realized->Mesh != GetSkeletalMeshAsset()) Show(*Realized);

    const FFFXRealizedModelLooks* Looks = Realization->FindLooks(FfxActor.ModelId);
    if (Looks && AppliedLooksRevision != Looks->Revision) ApplyLooks(*Looks);
}

FBoxSphereBounds UFFXRealizedMeshComponent::CalcBounds(const FTransform& LocalToWorld) const
{
    const TArray<FTransform>& Pose = GetComponentSpaceTransforms();
    if (!GetSkeletalMeshAsset() || Pose.IsEmpty()) return Super::CalcBounds(LocalToWorld);
    // Bot: Hands measure what they hold by its bounds, so a weapon has no room added around it.
    if (FfxActor.IsSet() && FFXModelPath::KindOf(FfxActor.ModelId) == FFXModelPath::WeaponKind) return Super::CalcBounds(LocalToWorld);
    return FBoxSphereBounds(BoxOfBones(Pose).ExpandBy(SurfaceReach)).TransformBy(LocalToWorld);
}

void UFFXRealizedMeshComponent::Show(const FFFXRealizedMesh& Realized)
{
    SurfaceReach = ReachPastBones(*Realized.Mesh);
    SetSkeletalMeshAsset(Realized.Mesh);
    Sections = Realized.Sections;
    AppliedLooksRevision.Reset();

    SectionPicks = PickedMaterials();
    SectionMaterials.Reset();
    SectionMaterials.SetNum(Sections.Num());
    for (int32 Section = 0; Section < Sections.Num(); ++Section) ShowMaterialSection(Section, Section, false, 0);

    PlayFfxAnimations(Realized);
    PlacePoints(Realized);
}

TArray<TObjectPtr<UMaterialInterface>> UFFXRealizedMeshComponent::PickedMaterials() const
{
    TArray<TObjectPtr<UMaterialInterface>> Materials;
    Materials.Init(Material, Sections.Num());

    const FString Model = FFXModelPath::Describe(FfxActor.ModelId);
    for (const FFFXMaterialSlot& Slot : Slots)
    {
        if (Slot.Model != Model || !Slot.Material) continue;

        const int32 Section = Sections.IndexOfByPredicate([&Slot](const FFFXSegmentId& Id) { return Id.Mesh == Slot.Mesh && Id.Segment == Slot.Part; });
        if (Section != INDEX_NONE) Materials[Section] = Slot.Material;
        else UE_LOG(LogTemp, Error, TEXT("[realized] %s: %s has no mesh %d part %d, so that slot's material shows nowhere"), *GetNameSafe(GetOwner()), *Model, Slot.Mesh, Slot.Part);
    }
    return Materials;
}

UMaterialInterface* UFFXRealizedMeshComponent::MaterialOf(int32 Section, const FFFXRealizedSegmentLook& Look) const
{
    if (SectionPicks[Section]) return SectionPicks[Section];
    if (!Look.Paint.bBlends) return SolidMaterial;

    const TOptional<bool> bSheer = Realization->IsSheer(FfxActor.ModelId, Sections[Section]);
    if (!bSheer) return nullptr;
    return *bSheer ? SeeThroughMaterial : SolidMaterial;
}

UMaterialInstanceDynamic& UFFXRealizedMeshComponent::Dress(int32 Section, UMaterialInterface& Worn)
{
    TObjectPtr<UMaterialInstanceDynamic>& SectionMaterial = SectionMaterials[Section];
    if (!SectionMaterial || SectionMaterial->Parent != &Worn)
    {
        SectionMaterial = UMaterialInstanceDynamic::Create(&Worn, this);
        SetMaterial(Section, SectionMaterial);
    }
    return *SectionMaterial;
}

void UFFXRealizedMeshComponent::PlacePoints(const FFFXRealizedMesh& Realized)
{
    for (const FFFXRealizedPoint& Point : Realized.Points)
    {
        if (!DoesSocketExist(Point.Bone))
        {
            UE_LOG(LogTemp, Error, TEXT("[realized] %s: %s's %s is on %s, which its mesh lacks; it has no %s"), *GetNameSafe(GetOwner()),
                   *FFXModelPath::Describe(FfxActor.ModelId), *Point.Name.ToString(), *Point.Bone.ToString(), *Point.Name.ToString());
            continue;
        }

        TObjectPtr<USceneComponent>* Placed = PointComponents.Find(Point.Name);
        if (!Placed)
        {
            // Bot: A point the owner authors itself wins, as it does on any stand-in.
            FFFXPointSocket Authored;
            if (FFXPointSockets::FindPoint({ GetOwner() }, Point.Name, Authored)) continue;

            USceneComponent* Component = NewObject<USceneComponent>(GetOwner(), Point.Name, RF_Transient);
            Component->RegisterComponent();
            Placed = &PointComponents.Add(Point.Name, Component);
        }
        (*Placed)->AttachToComponent(this, FAttachmentTransformRules::KeepRelativeTransform, Point.Bone);
        (*Placed)->SetRelativeLocation(Point.Location);
    }
}

void UFFXRealizedMeshComponent::PlayFfxAnimations(const FFFXRealizedMesh& Realized)
{
    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    const TSharedPtr<FFFXActorPoseSource> PoseSource = Hub->MakePoseSource(FfxActor, *GetDefault<UFFXVanillaSkeletonProfile>());
    if (!PoseSource) return;

    SetAnimInstanceClass(UFFXClipAnimInstance::StaticClass());
    UFFXClipAnimInstance* Animation = CastChecked<UFFXClipAnimInstance>(GetAnimInstance());
    Animation->SetPoseSource(PoseSource.ToSharedRef(), nullptr);
    ClothRig = Realized.Cloth ? MakeShared<FFFXClothRig>(Realized.Cloth.ToSharedRef(), Cloth) : TSharedPtr<FFFXClothRig>();
    Animation->SetCloth(ClothRig);
}

void UFFXRealizedMeshComponent::ApplyLooks(const FFFXRealizedModelLooks& Looks)
{
    if (Looks.Session != TexturesSession)
    {
        TexturesById.Empty();
        TexturesSession = Looks.Session;
    }

    bool bComplete = true;
    TArray<bool> bShows;
    bShows.SetNumZeroed(Sections.Num());
    for (int32 Section = 0; Section < Sections.Num(); ++Section)
    {
        const FFFXRealizedSegmentLook* Look = Looks.Looks.Find(Sections[Section]);
        UMaterialInterface* Known = Look ? MaterialOf(Section, *Look) : nullptr;
        bComplete &= Known || !Look;

        // Bot: A part keeps what it wears while its texture is measured.
        const UMaterialInstanceDynamic* Dressed = SectionMaterials[Section];
        UMaterialInterface* Worn = Known || !Look || !Dressed ? Known : Dressed->Parent.Get();
        bShows[Section] = Worn && !Look->bHidden;
        if (Worn) bComplete &= ApplyLook(Dress(Section, *Worn), *Look);
    }

    // Bot: A texture FFX has only just shared may not open, or have been measured, yet; left unapplied, the looks are applied again next tick.
    // Bot: Looks that show nothing come before FFX first draws the model, so they never make it complete.
    if (bComplete && bShows.Contains(true)) AppliedLooksRevision = Looks.Revision;

    const bool bMayShow = !bHiddenUntilComplete || IsComplete();
    for (int32 Section = 0; Section < Sections.Num(); ++Section) ShowMaterialSection(Section, Section, bMayShow && bShows[Section], 0);
}

bool UFFXRealizedMeshComponent::ApplyLook(UMaterialInstanceDynamic& SectionMaterial, const FFFXRealizedSegmentLook& Look)
{
    SectionMaterial.SetScalarParameterValue(AlphaThresholdParameter, Look.Paint.AlphaThreshold);
    SectionMaterial.SetVectorParameterValue(MaterialColourParameter, Look.Paint.MaterialColour);
    SectionMaterial.SetScalarParameterValue(BlendsParameter, Look.Paint.bBlends ? 1.0f : 0.0f);

    bool bComplete = true;
    UFFXMirrorTexture* BaseTexture = OpenTexture(Look.Paint.TextureId);
    if (BaseTexture) SectionMaterial.SetTextureParameterValue(FfxTextureParameter, BaseTexture);
    bComplete &= BaseTexture != nullptr || Look.Paint.TextureId == INDEX_NONE;

    for (int32 Patch = 0; Patch < Look.Patches.Num(); ++Patch)
    {
        const FFFXTexturePatch& Stamp = Look.Patches[Patch];
        UFFXMirrorTexture* Texture = OpenTexture(Stamp.TextureId);
        if (Texture) SectionMaterial.SetTextureParameterValue(PatchParameter(Patch, TEXT("Texture")), Texture);
        bComplete &= Texture != nullptr || Stamp.TextureId == INDEX_NONE;

        SectionMaterial.SetVectorParameterValue(PatchParameter(Patch, TEXT("Rect")), FLinearColor(Stamp.Rect.X, Stamp.Rect.Y, Stamp.Rect.Z, Stamp.Rect.W));
        SectionMaterial.SetScalarParameterValue(PatchParameter(Patch, TEXT("Weight")), Texture ? Stamp.Weight : 0.0f);
    }
    return bComplete;
}

UFFXMirrorTexture* UFFXRealizedMeshComponent::OpenTexture(int32 TextureId)
{
    if (TextureId == INDEX_NONE) return nullptr;
    if (const TObjectPtr<UFFXMirrorTexture>* Known = TexturesById.Find(TextureId)) return *Known;

    UFFXMirrorTexture* Texture = FFXSceneTextureLibrary::OpenSharedTexture(TexturesSession, TextureId, this);
    if (Texture) TexturesById.Add(TextureId, Texture);
    return Texture;
}
