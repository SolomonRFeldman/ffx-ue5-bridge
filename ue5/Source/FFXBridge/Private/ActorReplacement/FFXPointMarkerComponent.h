#pragma once

#include "CoreMinimal.h"
#include "Components/PrimitiveComponent.h"
#include "FFXPointMarkerComponent.generated.h"

// Bot: An editor-only marker for a point: its three axes and a dot, drawn in front of everything so a point inside a
// body still shows.
UCLASS(NotBlueprintable)
class UFFXPointMarkerComponent : public UPrimitiveComponent
{
    GENERATED_BODY()

public:
    UFFXPointMarkerComponent();

    virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
    virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
};
