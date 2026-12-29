#pragma once

#include "CoreMinimal.h"
#include "FFXLevelTypes.generated.h"

// Where FFX is in its run of a level's effect. Bot: The values are the mod's LevelEffectRunState.
UENUM(BlueprintType)
enum class EFFXLevelEffectRunState : uint8
{
    Stopped = 0,
    Waiting = 1,
    Running = 2,
    Hidden  = 3,
};

// One triangle of the ground FFX's characters stand on, with how lit FFX finds a character at each corner: 0.15 in the
// darkest shade, 1 fully lit.
USTRUCT(BlueprintType)
struct FFFXGroundTriangle
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX") FVector A = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category = "FFX") FVector B = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category = "FFX") FVector C = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category = "FFX") float LightA = 1.0f;
    UPROPERTY(BlueprintReadOnly, Category = "FFX") float LightB = 1.0f;
    UPROPERTY(BlueprintReadOnly, Category = "FFX") float LightC = 1.0f;

    // Whether the player may walk on it now; scripts block and open some.
    UPROPERTY(BlueprintReadOnly, Category = "FFX") bool bWalkable = false;
};

// The ground of a level, which FFX's characters stand on.
USTRUCT(BlueprintType)
struct FFFXLevelGround
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXGroundTriangle> Triangles;

    // Whether FFX shades its characters by the ground here. Where it doesn't, every corner is fully lit.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bShaded = false;
};

// A spot on the ground.
USTRUCT(BlueprintType)
struct FFFXGroundPoint
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Location = FVector::ZeroVector;

    // How lit FFX finds a character standing there: 0.15 in the darkest shade, 1 fully lit.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Light = 1.0f;

    // Whether the player may walk there now.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bWalkable = false;
};

// One of the three directional lights FFX lights every character in a level with.
USTRUCT(BlueprintType)
struct FFFXRigLight
{
    GENERATED_BODY()

    // As FFX adds it up, intensity included.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FLinearColor Colour = FLinearColor::Black;

    // The way it shines.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Direction = FVector::DownVector;

    bool operator==(const FFFXRigLight& Other) const { return Colour == Other.Colour && Direction == Other.Direction; }
};

// A point light the room's script places for its characters.
USTRUCT(BlueprintType)
struct FFFXLevelLight
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Location = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FLinearColor Colour = FLinearColor::Black;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Radius = 0.0f;

    // Its light at a distance is 1 - (distance / Radius) ^ FalloffExponent.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float FalloffExponent = 1.0f;
};

// The fog FFX blends into its characters: none nearer than Near, at most Limit from Far on.
USTRUCT(BlueprintType)
struct FFFXLevelFog
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FLinearColor Colour = FLinearColor::Black;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Near = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Far = 0.0f;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Curve = 1.0f;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Limit = 0.0f;
};

// What FFX lights its characters with in a level.
USTRUCT(BlueprintType)
struct FFFXLevelLighting
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXRigLight> Rig;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FLinearColor Ambient = FLinearColor::Black;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXLevelFog Fog;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXLevelLight> PointLights;
};

// FFX's wind.
USTRUCT(BlueprintType)
struct FFFXWindState
{
    GENERATED_BODY()

    // Which way it blows, in the world.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Direction = FVector::ForwardVector;

    // FFX's own strength for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Strength = 0.0f;

    // As a real wind speed, in m/s, as Wind Directional Sources and Chaos Cloth take it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float MetresPerSecond = 0.0f;
};
