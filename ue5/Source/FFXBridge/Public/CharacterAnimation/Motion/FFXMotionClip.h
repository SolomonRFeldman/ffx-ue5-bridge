#pragma once

#include "CoreMinimal.h"

// Bot: An FFX clip record, read in place: 9 channels per bone (rx ry rz tx ty tz sx sy sz) in FFX's units of
// s16 / 4096. FFX packs each animated channel as a delta stream that only reads forward, so the clip keeps every
// stream's reader state each CheckpointFrames frames and reads a frame on from the checkpoint before it. Format:
// "Motion data" in docs/bot/ffx-character-animation.md. Immutable once read, any thread.
struct FFXBRIDGE_API FFFXMotionClip
{
    static constexpr int32 ChannelsPerBone = 9;

    // Bot: FFX advances one clip frame per 30 Hz game update.
    static constexpr float FramesPerSecond = 30.0f;

    int32 FrameCount = 0;
    int32 BoneCount  = 0;

    // Bot: Model << 16 | sequence id of the first motion that plays the clip; -1 when none does.
    // Set by LoadFile from the dump header.
    int32 GlobalMotionId = -1;

    static void Read(TConstArrayView<uint8> Record, FFFXMotionClip& Out);

    // Bot: Reads an 'FXMC' v2 dump written by the mod's MotionBankDump.
    static bool LoadFile(const FString& Path, FFFXMotionClip& Out, FString& Error);

    // Bot: The bone's parent-local matrix exactly as FFX's palette holds it (FFXBoneLocal).
    // TranslationFactor is the playing model's (FFFXModelSkeleton).
    FMatrix LocalMatrix(int32 Frame, int32 Bone, double TranslationFactor) const;

private:
    static constexpr int32 CheckpointFrames = 16;

    enum class EChannelType : uint8 { Zero = 0, One = 1, Constant = 2, Stream = 3 };

    struct FStreamReader
    {
        int32 Cursor = 0;
        int16 Value  = 0;
        int16 Delta  = 0;
        uint8 Run    = 0;

        void Advance(const TArray<uint8>& Record, int32 Frames);
    };

    struct FChannel
    {
        EChannelType Type = EChannelType::Zero;
        int16 Constant = 0;
        int32 FirstCheckpoint = 0;
    };

    void IndexStream(int32 StreamStart, FChannel& Channel);
    float ChannelValue(int32 Frame, int32 Channel) const;

    TArray<uint8>         Record;
    TArray<FChannel>      Channels;
    TArray<FStreamReader> Checkpoints;
};
