#include "Effects/FFXLevelEffectInstanceChannel.h"

namespace
{
    const TCHAR*     LevelEffectSectionName   = TEXT("FFX_UE5_LevelEffects");
    constexpr uint32 LevelEffectLayoutVersion = 4;

    constexpr int32 OffLevelLength         = 12;
    constexpr int32 OffLevelName           = 16;
    constexpr int32 MaxLevelName           = 48;
    constexpr int32 InstanceEntry      = 0;
    constexpr int32 InstanceRunState   = 2;
    constexpr int32 InstanceHasMatrix  = 3;
    constexpr int32 InstanceBound      = 4;
    constexpr int32 InstanceBone       = 6;
    constexpr int32 InstanceMatrix     = 8;
    constexpr int32 InstanceActor      = 72;
    constexpr int32 MatrixElementSize  = 4;

    constexpr int32 OffInstances           = 64;
    constexpr int32 InstanceStride         = InstanceActor + FFXBattleParticipantLayout::Stride;
    constexpr int32 MaxInstances           = 128;
    constexpr int32 LevelEffectSectionSize = OffInstances + MaxInstances * InstanceStride;
}

FFXLevelEffectInstanceChannel::FFXLevelEffectInstanceChannel()
    : Reader(LevelEffectSectionName, LevelEffectSectionSize)
{
}

bool FFXLevelEffectInstanceChannel::TryRead(FFFXLevelEffectSnapshot& Out)
{
    FFFXLevelEffectSnapshot Decoded;
    if (!Reader.IsPublished() || !Decode(Decoded)) return false;

    Out = MoveTemp(Decoded);
    return true;
}

bool FFXLevelEffectInstanceChannel::Decode(FFFXLevelEffectSnapshot& Out)
{
    const uint32 Layout = Reader.Layout();
    if (Layout != LevelEffectLayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, LevelEffectLayoutVersion));
        return false;
    }

    const uint32 Count       = Reader.Count();
    const uint16 LevelLength = Reader.ReadAt<uint16>(OffLevelLength);
    if (Count > MaxInstances || LevelLength > MaxLevelName)
    {
        ReportLayout(FString::Printf(TEXT("%u instances and a %u byte level name"), Count, LevelLength));
        return false;
    }

    const FUTF8ToTCHAR Level(reinterpret_cast<const ANSICHAR*>(Reader.BytesAt(OffLevelName)), LevelLength);
    Out.LevelName = FString(Level.Length(), Level.Get());

    Out.Instances.SetNum(Count);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        const int32 At = OffInstances + static_cast<int32>(Index) * InstanceStride;
        const uint8 RunState = Reader.ReadAt<uint8>(At + InstanceRunState);
        if (RunState > static_cast<uint8>(EFFXLevelEffectRunState::Hidden))
        {
            ReportLayout(FString::Printf(TEXT("run state %u"), RunState));
            return false;
        }

        FFFXLevelEffectInstance& Instance = Out.Instances[Index];
        Instance.Entry           = Reader.ReadAt<uint16>(At + InstanceEntry);
        Instance.RunState        = static_cast<EFFXLevelEffectRunState>(RunState);
        Instance.bHasWorldMatrix = Reader.ReadAt<uint8>(At + InstanceHasMatrix) != 0;
        for (int32 Row = 0; Row < 4; ++Row)
        {
            for (int32 Column = 0; Column < 4; ++Column)
            {
                Instance.WorldMatrix.M[Row][Column] = Reader.ReadAt<float>(At + InstanceMatrix + (Row * 4 + Column) * MatrixElementSize);
            }
        }
        Instance.bBoundToActor = Reader.ReadAt<uint8>(At + InstanceBound) != 0;
        if (Instance.bBoundToActor)
        {
            Instance.BoundBone = Reader.ReadAt<uint16>(At + InstanceBone);
            FFXBattleParticipantLayout::Read(Reader.BytesAt(At + InstanceActor), Instance.BoundActor);
        }
    }
    return true;
}

void FFXLevelEffectInstanceChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[level-effects] %s holds %s; rebuild the mod and the plugin together. No level effect is spawned."),
           LevelEffectSectionName, *Problem);
}
