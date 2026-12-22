#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Realization/FFXClothSettings.h"
#include "FFXRealizedMeshComponent.generated.h"

class FFFXClothRig;
class UFFXMirrorTexture;
class UFFXRealizationSubsystem;
class UMaterialInstanceDynamic;
struct FFFXRealizedMesh;
struct FFFXRealizedModelLooks;
struct FFFXRealizedSegmentLook;

// Bot: One section's materials, each given the same FFX look: the one it is drawn with, then those of its see-through pass.
USTRUCT()
struct FFFXRealizedSectionMaterials
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
};

// Bot: Shows this stand-in's FFX model with a material of the stand-in's own: FFX's geometry, built in UE5 and posed by
// FFX's animations, each segment given the texture FFX draws it with and FFX's live texture patches, and shown only while FFX draws it. Gives a weapon's
// owner FFX_TrailStart and FFX_TrailEnd components where FFX's point table puts the weapon's points 14 and 1.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXRealizedMeshComponent : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    UFFXRealizedMeshComponent();

    // Applied to every segment. Receives the segment's FFX texture in Texture Parameter, AlphaThreshold (FFX discards
    // pixels whose alpha is below it), MaterialColour (FFX's tint and fade) and, per patch n = 1..6, PatchnTexture,
    // PatchnRect (translate u, v, scale u, v) and PatchnWeight; and Blends, 1 where FFX lets what is behind show through.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TObjectPtr<UMaterialInterface> Material;

    // Translucent, drawn over Material with the same parameters, for pixels FFX lets what is behind show through. Custom
    // depth holds the model's nearest surface, drawn with Material at a SolidAlpha of 0.02: the alpha from which it
    // draws a blended pixel. Empty for none.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TObjectPtr<UMaterialInterface> SeeThroughMaterial;

    // The texture parameter of Material that receives each segment's FFX texture.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FName TextureParameter = TEXT("Texture");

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
    void ShowSeeThrough();
    UMaterialInstanceDynamic* AddMaterial(int32 Section, UMaterialInterface& Parent);
    void PlayFfxAnimations(const FFFXRealizedMesh& Realized);
    void PlacePoints(const FFFXRealizedMesh& Realized);
    void ApplyLooks(const FFFXRealizedModelLooks& Looks);
    void ShowSection(int32 Section, bool bShow);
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
    TArray<FFFXRealizedSectionMaterials> SectionMaterials;

    // Bot: The model again, in custom depth alone, which tells the see-through pass its nearest surface.
    UPROPERTY(Transient)
    TObjectPtr<USkeletalMeshComponent> NearestSurface;

    UPROPERTY(Transient)
    TMap<FName, TObjectPtr<USceneComponent>> PointComponents;

    UPROPERTY(Transient)
    TMap<int32, TObjectPtr<UFFXMirrorTexture>> TexturesById;
    uint32 TexturesSession = 0;
};
