#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXLevelTypes.h"
#include "FFXRoomLights.generated.h"

class UDirectionalLightComponent;
class UFFXLevelSubsystem;
class UFFXRoomReplacementComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class UPointLightComponent;
class USkyLightComponent;
class UTexture2D;
class UTextureCube;

// Bot: Lights the room as brightly as FFX lights its own characters, as real light: FFX's room rig as three
// directional key lights, which give replacements highlights and shadows their textures don't have painted in, and a
// sky light carrying the rest of the rig, together shading an unshadowed surface as FFX does; one point light for each
// light FFX's room script places; and FFX's character fog over UE5's own pixels. The key lights dim wherever FFX paints
// shade on the room's walkmesh, through a light function; the sky and point lights by its average. The project's Lumen bounces it between replacements and occludes the sky under them. It
// claims the room's lighting, so a mod's level that lights the room replaces all of it.
UCLASS(ClassGroup = (FFX), DisplayName = "FFX Room Lights")
class FFXBRIDGE_API AFFXRoomLights : public AActor
{
    GENERATED_BODY()

public:
    AFFXRoomLights();

    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    // Scales all of FFX's light; at 1 and exposure EV 0 a surface FFX lights at its texture colour shows its own.
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (ClampMin = "0"))
    float Brightness = 1.0f;

private:
    // Bot: Whether that changed the shade.
    bool FollowGround(const UFFXLevelSubsystem& Level);
    void ApplyRig(const FFFXLevelLighting& Lighting);
    void ApplyBrightness();
    void ApplyFog(const FFFXLevelFog& Fog);
    void ApplyShade(const FFFXLevelGround& Ground);
    void ApplyPointLights(const TArray<FFFXLevelLight>& RoomLights, float ShadeLight);
    UPointLightComponent* PointLightAt(int32 Index);

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXRoomReplacementComponent> Replacement;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<USkyLightComponent> Shading;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TArray<TObjectPtr<UDirectionalLightComponent>> KeyLights;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UPostProcessComponent> CharacterLook;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Fog;

    UPROPERTY(Transient)
    TObjectPtr<UTextureCube> ShadingSky;

    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> ShadeFunction;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> ShadeTexture;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UPointLightComponent>> PointLights;

    uint32 LightingRevision = 0;
    uint32 GroundRevision = 0;
    FFFXLevelGround ShownGround;
    float MeanShadeLight = 1.0f;
    FFFXLevelLighting Lit;
    FFFXLevelLighting Shaded;
    FLinearColor KeyColours[3] = {};
};
