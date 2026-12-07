#include "CharacterAnimation/Skeleton/FFXChrData.h"

#include "CharacterAnimation/Skeleton/FFXBoneLocal.h"
#include "CharacterAnimation/Skeleton/FFXFxskReader.h"

namespace
{
    constexpr double RestRotationUnitsPerDegree = 100.0;
    constexpr double RestTranslationUnits       = 1000.0;
    constexpr int32  RestScaleUnits             = 4096;

    constexpr uint16 NoRelationBone = 0xFFFF;
}

bool FFXFxsk::FChrData::Read(FReader& Reader)
{
    Bones.Reset();
    Parts.Reset();
    Relations.Reset();
    Points.Reset();

    // Bot: Overrun only on a partial read (FFFXSkeletonFile::ReadClipOwners), which then reads the whole file.
    const int32 BoneCount = Reader.Read<int32>();
    for (int32 Bone = 0; Bone < BoneCount && !Reader.bOverrun; ++Bone)
    {
        FBone& Out = Bones.AddDefaulted_GetRef();
        Out.Parent = Reader.Read<int16>();
        for (int16& Field : Out.Rest) Field = Reader.Read<int16>();
    }

    const int32 PartCount = Reader.Read<int32>();
    for (int32 Part = 0; Part < PartCount && !Reader.bOverrun; ++Part)
    {
        FPart& Out = Parts.AddDefaulted_GetRef();
        Out.Bone     = Reader.Read<uint16>();
        Out.bSkinned = Reader.Read<uint8>() != 0;
    }

    const int32 RelationCount = Reader.Read<int32>();
    for (int32 Relation = 0; Relation < RelationCount && !Reader.bOverrun; ++Relation)
    {
        FRelation& Out = Relations.AddDefaulted_GetRef();
        Out.SourceModel = Reader.Read<uint16>();

        const int32 ChannelCount = Reader.Read<uint16>();
        for (int32 Channel = 0; Channel < ChannelCount && !Reader.bOverrun; ++Channel)
        {
            const uint16 Bone = Reader.Read<uint16>();
            Out.BoneByChannel.Add(Bone == NoRelationBone ? INDEX_NONE : int32(Bone));
        }
    }

    TranslationFactor = Reader.Read<float>();

    const int32 PointCount = Reader.Read<int32>();
    for (int32 Point = 0; Point < PointCount && !Reader.bOverrun; ++Point)
    {
        FPoint& Out = Points.AddDefaulted_GetRef();
        Out.Point  = Reader.Read<uint8>();
        Out.Bone   = Reader.Read<uint16>();
        Out.Offset = FVector(Reader.Read<FVector3f>());
    }
    return !Reader.bOverrun;
}

FMatrix FFXFxsk::FChrData::RestLocal(int32 Bone) const
{
    return ComposeRest(Bone, false);
}

FMatrix FFXFxsk::FChrData::BindableRestLocal(int32 Bone) const
{
    return ComposeRest(Bone, true);
}

// Bot: FUN_008277f0 divides the scale fields as integers, truncating toward zero.
FMatrix FFXFxsk::FChrData::ComposeRest(int32 Bone, bool bBindable) const
{
    const int16* Rest = Bones[Bone].Rest;
    const auto Radians = [](int16 Centidegrees) { return FMath::DegreesToRadians(Centidegrees / RestRotationUnitsPerDegree); };
    const auto Scale   = [bBindable](int16 Units)
    {
        const int32 Whole = int32(Units) / RestScaleUnits;
        return double(Whole == 0 && bBindable ? 1 : Whole);
    };

    return FFXBoneLocal::Compose(
        FVector(Radians(Rest[0]), Radians(Rest[1]), Radians(Rest[2])),
        FVector(Rest[3], Rest[4], Rest[5]) / RestTranslationUnits,
        FVector(Scale(Rest[6]), Scale(Rest[7]), Scale(Rest[8])));
}
