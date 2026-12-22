#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Containers/StaticArray.h"

// Bot: One CHR_TEXTURE_ANIMATION patch: TextureId stamped over the base texture where (uv - Rect.xy) / Rect.zw falls
// inside the unit square, blended in by Weight.
struct FFFXTexturePatch
{
    int32     TextureId = INDEX_NONE;
    FVector4f Rect      = FVector4f(0.0f, 0.0f, 1.0f, 1.0f);
    float     Weight    = 0.0f;
};

// Bot: How FFX last drew one segment of a realized model: its texture, the alpha below which it discards pixels
// (0: never), its MaterialColour (the tint and fade FFX multiplies every pixel by), whether its alpha lets what is
// behind show through, and its texture patches; and whether FFX hides it now.
struct FFFXRealizedSegmentLook
{
    static constexpr int32 PatchCount = 6;

    bool         bHidden        = false;
    int32        TextureId      = INDEX_NONE;
    float        AlphaThreshold = 0.0f;
    FLinearColor MaterialColour = FLinearColor::White;
    bool         bBlends        = false;

    TStaticArray<FFFXTexturePatch, PatchCount> Patches;
};

// Bot: Only segments FFX has drawn since the model was realized.
using FFFXRealizedLooks = TMap<FFFXSegmentId, FFFXRealizedSegmentLook>;

// Bot: The 'FXLK' v4 payload the mod's RealizedLookCapture.cs writes, little-endian: u32 magic, u16 version, u16 patch
// count, u32 session, i32 segment count, then per segment u16 mesh, u16 segment, i32 hidden, i32 texture id, f32 alpha threshold, f32 x4
// MaterialColour, i32 blends and, per patch, i32 texture id, f32 translate u, v, scale u, v and weight. Texture ids name the
// FFX_GPU_Texture_<session>_<id> shares; -1 is none.
namespace FFXRealizedLookPayload
{
    bool Parse(const TArray<uint8>& Bytes, uint32& OutSession, FFFXRealizedLooks& Out, FString& Error);
}
