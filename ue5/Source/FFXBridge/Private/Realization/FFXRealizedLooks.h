#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "FFXRealizedLooks.generated.h"

// Bot: One CHR_TEXTURE_ANIMATION patch: TextureId stamped over the base texture where (uv - Rect.xy) / Rect.zw falls
// inside the unit square, blended in by Weight.
USTRUCT()
struct FFFXTexturePatch
{
    GENERATED_BODY()

    UPROPERTY() int32 TextureId = INDEX_NONE;
    UPROPERTY() FVector4f Rect = FVector4f(0.0f, 0.0f, 1.0f, 1.0f);
    UPROPERTY() float Weight = 0.0f;
};

// Bot: How FFX last drew a segment: its texture, the alpha below which it discards pixels (0: never), its MaterialColour
// (the tint and fade FFX multiplies every pixel by), and whether its alpha lets what is behind show through.
USTRUCT()
struct FFFXSegmentPaint
{
    GENERATED_BODY()

    UPROPERTY() int32 TextureId = INDEX_NONE;
    UPROPERTY() float AlphaThreshold = 0.0f;
    UPROPERTY() FLinearColor MaterialColour = FLinearColor::White;
    UPROPERTY() bool bBlends = false;
};

// Bot: One segment of a realized model as FFX last drew it, with its texture patches, and whether FFX hides it now.
USTRUCT()
struct FFFXRealizedSegmentLook
{
    GENERATED_BODY()

    UPROPERTY() uint16 Mesh = 0;
    UPROPERTY() uint16 Segment = 0;
    UPROPERTY() bool bHidden = false;
    UPROPERTY() FFFXSegmentPaint Paint;
    UPROPERTY() TArray<FFFXTexturePatch> Patches;
};

// Bot: A piece of the store ffx.realized-looks, by the names of the mod's RealizedLooks.cs. Texture ids name the
// FFX_GPU_Texture_<session>_<id> shares; -1 is none.
USTRUCT()
struct FFFXSentLooks
{
    GENERATED_BODY()

    UPROPERTY() uint32 Session = 0;
    UPROPERTY() TArray<FFFXRealizedSegmentLook> Segments;
};

// Bot: Only segments FFX has drawn since the model was realized.
using FFFXRealizedLooks = TMap<FFFXSegmentId, FFFXRealizedSegmentLook>;
