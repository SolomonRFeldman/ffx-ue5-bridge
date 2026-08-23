#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSceneMirrorQuad.generated.h"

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

private:
    static constexpr int32 MirrorSlotCount = 8;

    bool EnsureMaterial();
    bool EnsureTextures();

    class UFFXBridgeComponent* ResolveBridge();

    void FaceCamera();

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> MirrorMaterial;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXMirrorTexture>> ColourTextures;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXMirrorTexture>> DepthTextures;

    TWeakObjectPtr<class UFFXBridgeComponent> Bridge;

    bool bWarnedMaterialMissing = false;
};

// Bot: Spawns the quad: it is plugin machinery rather than level content, so a level cannot forget it.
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

private:
    UPROPERTY(Transient)
    TObjectPtr<AActor> QuadActor;
};
