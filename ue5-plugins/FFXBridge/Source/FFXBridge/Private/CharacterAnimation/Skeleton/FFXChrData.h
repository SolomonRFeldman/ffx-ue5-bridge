#pragma once

#include "CoreMinimal.h"

namespace FFXFxsk
{
    struct FReader;

    // Bot: A model's CHRDATA as an FXSK carries it: bones (parents first), parts, relations to other models'
    // clips, the clip translation factor and the model's points. Rest: rotation in centidegrees, translation in
    // thousandths, scale in 4096ths.
    struct FChrData
    {
        struct FBone
        {
            int32 Parent = INDEX_NONE;
            int16 Rest[9] = {};
        };

        struct FPart
        {
            int32 Bone = INDEX_NONE;
            bool  bSkinned = false;
        };

        struct FRelation
        {
            uint16 SourceModel = 0;
            TArray<int32> BoneByChannel;
        };

        // Bot: Where FFX puts a model point (FUN_008350f0): Offset, in model units, in Bone's frame.
        struct FPoint
        {
            uint8   Point = 0;
            int32   Bone = INDEX_NONE;
            FVector Offset = FVector::ZeroVector;
        };

        TArray<FBone>     Bones;
        TArray<FPart>     Parts;
        TArray<FRelation> Relations;
        double            TranslationFactor = 0.0;
        TArray<FPoint>    Points;

        // Bot: False when the reader runs out.
        bool Read(FReader& Reader);

        // Bot: The bone's matrix as FUN_008277f0 seeds it, before any clip writes it. Matches FFX's own
        // bone matrices for every weapon checked (2026-10-22).
        FMatrix RestLocal(int32 Bone) const;

        // Bot: RestLocal with each scale axis FFX rests at zero taken as 1, so a bind pose built on it
        // stays invertible: the integer divide zeroes every scale field below 4096 (2048, 4095 and
        // others in the 2026-10-22 dump), which hides a bone until a clip scales it up.
        FMatrix BindableRestLocal(int32 Bone) const;

    private:
        FMatrix ComposeRest(int32 Bone, bool bBindable) const;
    };
}
