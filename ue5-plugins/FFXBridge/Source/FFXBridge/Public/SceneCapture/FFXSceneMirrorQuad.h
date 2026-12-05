#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "FFXBridgeLink.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSceneMirrorQuad.generated.h"

class FFXDisplayInverse;
class FFXExposureMask;
class UFFXMirrorTexture;
class UMaterialInstanceDynamic;

// Bot: Carries the mirrored vanilla layer as ordinary base-pass geometry: a screen-covering quad whose
// Unlit material samples FFX's shared colour and depth and places each pixel with Pixel Depth Offset.
// PDO only pushes pixels away from the camera, so the quad sits at the near plane.
UCLASS(ClassGroup = (FFX), meta = (BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXSceneMirrorQuad : public UStaticMeshComponent
{
    GENERATED_BODY()

public:
    UFFXSceneMirrorQuad();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX Scene Mirror")
    float Brightness = 1.0f;

    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

    virtual FPrimitiveSceneProxy* CreateStaticMeshSceneProxy(
        Nanite::FMaterialAudit& NaniteMaterials, bool bCreateNanite) override;

private:
    bool EnsureMaterial();

    class FFXExposureMask* ResolveExposureMask() const;

    void Hide();

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> MirrorMaterial;

    FFXBridgeLink Bridge;

    bool bWarnedMaterialMissing = false;
};

// Bot: Owns the mirror layer's plugin machinery - its opaque and transparent quads, the exposure mask and the display
// inverse - so that a level cannot forget it.
UCLASS()
class FFXBRIDGE_API UFFXSceneMirrorSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override
    {
        return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
    }

    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    TSharedPtr<FFXExposureMask, ESPMode::ThreadSafe> GetExposureMask() const { return ExposureMask; }
    TSharedPtr<FFXDisplayInverse, ESPMode::ThreadSafe> GetDisplayInverse() const { return DisplayInverse; }

private:
    UPROPERTY(Transient)
    TObjectPtr<AActor> QuadActor;

    TSharedPtr<FFXExposureMask, ESPMode::ThreadSafe> ExposureMask;
    TSharedPtr<FFXDisplayInverse, ESPMode::ThreadSafe> DisplayInverse;
};
