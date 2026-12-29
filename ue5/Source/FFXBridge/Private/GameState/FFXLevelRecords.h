#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXLevelTypes.h"
#include "FFXLevelRecords.generated.h"

// Bot: The channels ffx.level and ffx.level.*, from the mod's LevelRecord.cs and LightingRecord.cs, in FFX's units. NextName is the
// level FFX is about to load, empty when none is known.

USTRUCT()
struct FFFXLevelRecord
{
    GENERATED_BODY()

    UPROPERTY() FString Name;
    UPROPERTY() FString NextName;
};

USTRUCT()
struct FFFXGroundTriangleRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 A = 0;
    UPROPERTY() int32 B = 0;
    UPROPERTY() int32 C = 0;
    UPROPERTY() bool bWalkable = false;
    UPROPERTY() float LitA = 1.0f;
    UPROPERTY() float LitB = 1.0f;
    UPROPERTY() float LitC = 1.0f;
};

USTRUCT()
struct FFFXGroundRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FVector> Points;
    UPROPERTY() TArray<FFFXGroundTriangleRecord> Triangles;
    UPROPERTY() bool bShaded = false;
};

USTRUCT()
struct FFFXRigLightRecord
{
    GENERATED_BODY()

    UPROPERTY() FVector Colour = FVector::ZeroVector;
    UPROPERTY() FVector Direction = FVector::ZeroVector;
};

USTRUCT()
struct FFFXFogRecord
{
    GENERATED_BODY()

    UPROPERTY() FVector Colour = FVector::ZeroVector;
    UPROPERTY() float Near = 0.0f;
    UPROPERTY() float Far = 0.0f;
    UPROPERTY() float Curve = 1.0f;
    UPROPERTY() float Limit = 0.0f;
};

USTRUCT()
struct FFFXPointLightRecord
{
    GENERATED_BODY()

    UPROPERTY() FVector FieldPosition = FVector::ZeroVector;
    UPROPERTY() FVector Colour = FVector::ZeroVector;
    UPROPERTY() float Radius = 0.0f;
    UPROPERTY() float FalloffExponent = 1.0f;
};

USTRUCT()
struct FFFXLightingRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXRigLightRecord> Rig;
    UPROPERTY() FVector Ambient = FVector::ZeroVector;
    UPROPERTY() FFFXFogRecord Fog;
    UPROPERTY() TArray<FFFXPointLightRecord> PointLights;
};

USTRUCT()
struct FFFXWindRecord
{
    GENERATED_BODY()

    UPROPERTY() float Strength = 0.0f;
    UPROPERTY() float YawDegrees = 0.0f;
    UPROPERTY() float PitchDegrees = 0.0f;
};

// Bot: From the mod's LevelEffectRecord.cs: every fp entry of the loaded room, by its index. WorldMatrix is FFX's row-vector matrix
// in field space (y down), as is BoneMatrix, the bone it is bound to as FFX last placed it there.
USTRUCT()
struct FFFXLevelEffectRecord
{
    GENERATED_BODY()

    UPROPERTY() EFFXLevelEffectRunState RunState = EFFXLevelEffectRunState::Stopped;
    UPROPERTY() bool bHasWorldMatrix = false;
    UPROPERTY() FMatrix WorldMatrix = FMatrix::Identity;
    UPROPERTY() int32 BoundToSlot = INDEX_NONE;
    UPROPERTY() int32 BoundBone = INDEX_NONE;
    UPROPERTY() bool bHasBoneMatrix = false;
    UPROPERTY() FMatrix BoneMatrix = FMatrix::Identity;
};

USTRUCT()
struct FFFXLevelEffectsRecord
{
    GENERATED_BODY()

    UPROPERTY() FString LevelName;
    UPROPERTY() TArray<FFFXLevelEffectRecord> Entries;
};

// Bot: What each record is in the world, in centimetres.
namespace FFXLevelRecords
{
    FFFXLevelGround ToGround(const FFFXGroundRecord& Record);
    FFFXLevelLighting ToLighting(const FFFXLightingRecord& Record);
    FFFXWindState ToWind(const FFFXWindRecord& Record);
    FTransform ToEffectTransform(const FMatrix& FieldMatrix);
    // Bot: With the axes that bone has on a body of ours that poses FFX's skeleton.
    FTransform ToBoneTransform(const FMatrix& FieldMatrix);
}
