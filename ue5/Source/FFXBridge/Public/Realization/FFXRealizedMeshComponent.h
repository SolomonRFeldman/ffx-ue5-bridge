#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Realization/FFXClothSettings.h"
#include "Realization/FFXMaterialSlot.h"
#include "FFXRealizedMeshComponent.generated.h"

class FFFXClothRig;
class UFFXActor;
class UFFXMirrorTexture;
class UFFXRealizationSubsystem;
class UMaterialInstanceDynamic;
struct FFFXRealizedMesh;
struct FFFXRealizedModelLooks;
struct FFFXRealizedSegmentLook;

// Bot: Shows this stand-in's FFX model lit by the room, in FFX's look or a material of the stand-in's own: FFX's geometry, built in UE5 and posed by
// FFX's animations, each segment given the texture FFX draws it with and FFX's live texture patches, and shown only while FFX draws it. Gives a weapon's
// owner FFX_TrailStart and FFX_TrailEnd components where FFX's point table puts the weapon's points 14 and 1.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXRealizedMeshComponent : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    UFFXRealizedMeshComponent();

    // Worn by every part of the model without a material in its slot. Empty wears FFX's own look, each part solid or
    // see-through as FFX draws it. Each part's receives FFX's texture in FFXTexture,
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

    // Bot: Whether the model shows as FFX draws it: its mesh built, and each part in its material and textures.
    bool IsComplete() const { return AppliedLooksRevision.IsSet(); }

    // Bot: Keeps every part hidden until the model is complete, for an actor FFX goes on drawing until then.
    bool bHiddenUntilComplete = false;

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // Bot: Around the posed bones: FFX's clips can carry the body metres from its actor, where the engine's bounds stay.
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
    void Show(const FFFXRealizedMesh& Realized);
    TArray<TObjectPtr<UMaterialInterface>> PickedMaterials() const;
    // Bot: The material a section wears under Look; null while it isn't known whether the part is sheer.
    UMaterialInterface* MaterialOf(int32 Section, const FFFXRealizedSegmentLook& Look) const;
    UMaterialInstanceDynamic& Dress(int32 Section, UMaterialInterface& Worn);
    void PlayFfxAnimations(const FFFXRealizedMesh& Realized);
    void PlacePoints(const FFFXRealizedMesh& Realized);
    void ApplyLooks(const FFFXRealizedModelLooks& Looks);
    bool ApplyLook(UMaterialInstanceDynamic& SectionMaterial, const FFFXRealizedSegmentLook& Look);
    UFFXMirrorTexture* OpenTexture(int32 TextureId);

    UPROPERTY(Transient)
    TObjectPtr<UFFXActor> FfxActor;
    UFFXRealizationSubsystem* Realization = nullptr;
    int32 TicksWithoutMesh = 0;

    // Bot: How far the mesh's surface reaches outside the box of its bones, at rest.
    double SurfaceReach = 0.0;

    TSharedPtr<FFFXClothRig> ClothRig;

    TArray<FFFXSegmentId> Sections;
    TOptional<uint32> AppliedLooksRevision;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> SolidMaterial;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> SeeThroughMaterial;

    // Bot: By section, the material picked for it; null where FFX's look decides.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> SectionPicks;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> SectionMaterials;

    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<USceneComponent>> PointComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UFFXMirrorTexture>> TexturesById;
    uint32 TexturesSession = 0;
};
