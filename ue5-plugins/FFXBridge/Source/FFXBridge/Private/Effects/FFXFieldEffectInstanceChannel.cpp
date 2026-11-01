#include "Effects/FFXFieldEffectInstanceChannel.h"

namespace
{
    const TCHAR*     SectionName   = TEXT("FFX_UE5_FieldEffects");
    constexpr uint32 LayoutVersion = 1;
    constexpr int32  ReadAttempts  = 4;

    constexpr int32 OffSequence    = 0;
    constexpr int32 OffLayout      = 4;
    constexpr int32 OffCount       = 8;
    constexpr int32 OffLevelLength = 12;
    constexpr int32 OffLevelName   = 16;
    constexpr int32 MaxLevelName   = 48;
    constexpr int32 OffInstances   = 64;
    constexpr int32 InstanceStride = 80;
    constexpr int32 MaxInstances   = 128;
    constexpr int32 SectionSize    = OffInstances + MaxInstances * InstanceStride;

    constexpr int32 InstanceEntry      = 0;
    constexpr int32 InstanceRunState   = 2;
    constexpr int32 InstanceHasMatrix  = 3;
    constexpr int32 InstanceDefinition = 8;
    constexpr int32 InstanceMatrix     = 16;
    constexpr int32 MatrixElementSize  = 4;

    template <typename T>
    T ReadAt(const TArray<uint8>& Bytes, int32 Offset)
    {
        T Value;
        FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(T));
        return Value;
    }
}

bool FFXFieldEffectInstanceChannel::TryRead(FFFXFieldEffectSnapshot& Out)
{
    if (!Section.IsOpen() && !Section.Open(SectionName, SectionSize, false)) return false;

    Copy.SetNumUninitialized(SectionSize);
    for (int32 Attempt = 0; Attempt < ReadAttempts; ++Attempt)
    {
        const uint32 SequenceBefore = Section.ReadUInt32(OffSequence);
        if (SequenceBefore == 0) return false;
        if (SequenceBefore & 1u) continue;

        FPlatformMisc::MemoryBarrier();
        Section.ReadBytes(0, Copy.GetData(), SectionSize);
        FPlatformMisc::MemoryBarrier();

        if (Section.ReadUInt32(OffSequence) != SequenceBefore) continue;
        return Decode(Out);
    }
    return false;
}

bool FFXFieldEffectInstanceChannel::Decode(FFFXFieldEffectSnapshot& Out)
{
    const uint32 Layout = ReadAt<uint32>(Copy, OffLayout);
    if (Layout != LayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, LayoutVersion));
        return false;
    }

    const uint32 Count       = ReadAt<uint32>(Copy, OffCount);
    const uint16 LevelLength = ReadAt<uint16>(Copy, OffLevelLength);
    if (Count > MaxInstances || LevelLength > MaxLevelName)
    {
        ReportLayout(FString::Printf(TEXT("%u instances and a %u byte level name"), Count, LevelLength));
        return false;
    }

    const FUTF8ToTCHAR Level(reinterpret_cast<const ANSICHAR*>(Copy.GetData() + OffLevelName), LevelLength);
    Out.LevelName = FString(Level.Length(), Level.Get());

    Out.Instances.SetNum(Count);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        const int32 At = OffInstances + static_cast<int32>(Index) * InstanceStride;
        const uint8 RunState = ReadAt<uint8>(Copy, At + InstanceRunState);
        if (RunState > static_cast<uint8>(EFFXFieldEffectRunState::Hidden))
        {
            ReportLayout(FString::Printf(TEXT("run state %u"), RunState));
            return false;
        }

        FFFXFieldEffectInstance& Instance = Out.Instances[Index];
        Instance.Entry           = ReadAt<uint16>(Copy, At + InstanceEntry);
        Instance.RunState        = static_cast<EFFXFieldEffectRunState>(RunState);
        Instance.bHasWorldMatrix = ReadAt<uint8>(Copy, At + InstanceHasMatrix) != 0;
        Instance.Definition      = ReadAt<uint64>(Copy, At + InstanceDefinition);
        for (int32 Row = 0; Row < 4; ++Row)
        {
            for (int32 Column = 0; Column < 4; ++Column)
            {
                Instance.WorldMatrix.M[Row][Column] = ReadAt<float>(Copy, At + InstanceMatrix + (Row * 4 + Column) * MatrixElementSize);
            }
        }
    }
    return true;
}

void FFXFieldEffectInstanceChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[field-effects] %s holds %s; rebuild the mod and the plugin together. No field effect is spawned."),
           SectionName, *Problem);
}
