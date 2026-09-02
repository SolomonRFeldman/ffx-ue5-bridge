#pragma once

#include "CoreMinimal.h"

// Bot: An FFX clip record decoded to per-frame channel values, 9 per bone (rx ry rz tx ty tz sx sy
// sz) in FFX's units of s16 / 4096. Format: "Motion data" in docs/bot/ffx-character-animation.md.
struct FFXBRIDGE_API FFFXMotionClip
{
    static constexpr int32 ChannelsPerBone = 9;

    // Bot: FFX advances one clip frame per 30 Hz game update.
    static constexpr float FramesPerSecond = 30.0f;

    int32 FrameCount = 0;
    int32 BoneCount  = 0;
    TArray<float> Values;

    // Bot: Model << 16 | sequence id of the first motion that plays the clip; -1 when none does.
    // Set by LoadFile from the dump header.
    int32 GlobalMotionId = -1;

    static void Decode(TConstArrayView<uint8> Record, FFFXMotionClip& Out);

    // Bot: Reads an 'FXMC' v2 dump written by the mod's MotionBankDump.
    static bool LoadFile(const FString& Path, FFFXMotionClip& Out, FString& Error);

    // Bot: The bone's parent-local matrix exactly as FFX's palette holds it (FFXBoneLocal).
    // TranslationFactor is the playing model's (FFFXModelSkeleton).
    FMatrix LocalMatrix(int32 Frame, int32 Bone, double TranslationFactor) const;

private:
    const float* BoneValues(int32 Frame, int32 Bone) const;
};
