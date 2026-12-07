#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Realization/FFXClothSettings.h"
#include "FFXRealizedMeshComponent.generated.h"

class UFFXMirrorTexture;
class UFFXRealizationSubsystem;
class UMaterialInstanceDynamic;
struct FFFXRealizedMesh;
struct FFFXRealizedModelLooks;
struct FFFXRealizedSegmentLook;

// Bot: Shows this actor's FFX weapon model as FFX draws it: FFX's own geometry, built in UE5 and posed by FFX's
// animations, each segment with the texture FFX draws it with and FFX's live texture patches on top, and gives its
// owner FFX_TrailStart and FFX_TrailEnd components where FFX's point table puts the weapon's points 14 and 1. Only
// weapons: characters are replaced, not realized.
UCLASS(ClassGroup=(FFX), meta=(BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXRealizedMeshComponent : public USkeletalMeshComponent
{
    GENERATED_BODY()

public:
    UFFXRealizedMeshComponent();

    // Applied to every segment. Receives the segment's FFX texture in Texture Parameter, AlphaThreshold (FFX discards
    // pixels whose alpha is below it), MaterialColour (FFX's tint and fade) and, per patch n = 1..6, PatchnTexture,
    // PatchnRect (translate u, v, scale u, v) and PatchnWeight.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TObjectPtr<UMaterialInterface> Material;

    // The texture parameter of Material that receives each segment's FFX texture.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FName TextureParameter = TEXT("Texture");

    // How the model's cloth moves, where FFX gives it any.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FFFXClothSettings Cloth;

    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
    void Show(const FFFXRealizedMesh& Realized);
    void PlayFfxAnimations(const FFFXRealizedMesh& Realized);
    void PlacePoints(const FFFXRealizedMesh& Realized);
    void ApplyLooks(const FFFXRealizedModelLooks& Looks);
    bool ApplyLook(UMaterialInstanceDynamic& SectionMaterial, const FFFXRealizedSegmentLook& Look);
    UFFXMirrorTexture* OpenTexture(int32 TextureId);

    FFFXActorHandle FfxActor;
    UFFXRealizationSubsystem* Realization = nullptr;
    int32 TicksWithoutMesh = 0;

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
