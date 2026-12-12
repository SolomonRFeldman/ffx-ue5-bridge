#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"
#include "FFXBridgeLink.h"
#include "FFXSceneTransparentQuad.generated.h"

class UMaterialInstanceDynamic;

// Bot: Carries FFX's blended draws and refraction water over UE5's own surfaces behind them, as UE5 translucency: a
// screen-covering quad whose translucent Unlit material lays them, premultiplied, wherever UE5 shows its own surface
// between them and FFX's opaque one. Where FFX's opaque surface shows, the mirror quad already holds them as FFX drew
// them. It sorts behind UE5's own translucency.
UCLASS(ClassGroup = (FFX))
class FFXBRIDGE_API UFFXSceneTransparentQuad : public UStaticMeshComponent
{
    GENERATED_BODY()

public:
    UFFXSceneTransparentQuad();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction) override;

    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

    virtual FPrimitiveSceneProxy* CreateStaticMeshSceneProxy(
        Nanite::FMaterialAudit& NaniteMaterials, bool bCreateNanite) override;

private:
    bool EnsureMaterial();

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> LayerMaterial;

    FFXBridgeLink Bridge;

    bool bWarnedMaterialMissing = false;
};
