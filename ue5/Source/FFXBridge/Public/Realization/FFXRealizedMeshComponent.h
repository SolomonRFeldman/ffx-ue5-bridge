#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Realization/FFXClothSettings.h"
#include "Realization/FFXMaterialSlot.h"
#include "FFXRealizedMeshComponent.generated.h"

class FFFXClothRig;
class UFFXMirrorTexture;
class UFFXRealizationSubsystem;
class UMaterialInstanceDynamic;
struct FFFXRealizedMesh;
struct FFFXRealizedModelLooks;
struct FFFXRealizedSegmentLook;

// Bot: Shows this stand-in's FFX model with a material of the stand-in's own: FFX's geometry, built in UE5 and posed by
// FFX's animations, each segment given the texture FFX draws it with and FFX's live texture patches, and shown only while FFX draws it. Gives a weapon's
// owner FFX_TrailStart and FFX_TrailEnd components where FFX's point table puts the weapon's points 14 and 1.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXRealizedMeshComponent : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    UFFXRealizedMeshComponent();

    // Worn by every part of the model without a material in its slot. Each part's receives FFX's texture in FFXTexture,
    // AlphaThreshold (FFX discards pixels whose alpha is below it), MaterialColour (FFX's tint and fade) and, per patch
    // n = 1..6, PatchnTexture, PatchnRect (translate u, v, scale u, v) and PatchnWeight; and Blends, 1 where FFX lets
    // what is behind show through.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TObjectPtr<UMaterialInterface> Material;

    // The model's parts, each with its own material where it needs one. Pull Slots lists those of the claimed models.
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (TitleProperty = "{Model} mesh {Mesh} part {Part}"))
    TArray<FFFXMaterialSlot> Slots;

    // How the model's cloth moves, where FFX gives it any.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FFFXClothSettings Cloth;

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // Bot: Around the posed bones: FFX's clips can carry the body metres from its actor, where the engine's bounds stay.
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
    void Show(const FFFXRealizedMesh& Realized);
    TArray<UMaterialInterface*> MaterialsBySection() const;
    void PlayFfxAnimations(const FFFXRealizedMesh& Realized);
    void PlacePoints(const FFFXRealizedMesh& Realized);
    void ApplyLooks(const FFFXRealizedModelLooks& Looks);
    bool ApplyLook(UMaterialInstanceDynamic& SectionMaterial, const FFFXRealizedSegmentLook& Look);
    UFFXMirrorTexture* OpenTexture(int32 TextureId);

    FFFXActorHandle FfxActor;
    UFFXRealizationSubsystem* Realization = nullptr;
    int32 TicksWithoutMesh = 0;

    // Bot: How far the mesh's surface reaches outside the box of its bones, at rest.
    double SurfaceReach = 0.0;

    TSharedPtr<FFFXClothRig> ClothRig;

    TArray<FFFXSegmentId> Sections;
    TOptional<uint32> AppliedLooksRevision;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> SectionMaterials;

    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<USceneComponent>> PointComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UFFXMirrorTexture>> TexturesById;
    uint32 TexturesSession = 0;
};
