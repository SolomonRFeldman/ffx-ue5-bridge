#include "Effects/FFXSpellCastChannel.h"

namespace
{
    const TCHAR*     SectionName   = TEXT("FFX_UE5_Spells");
    constexpr uint32 LayoutVersion = 2;
    constexpr int32  ReadAttempts  = 4;

    constexpr int32 OffSequence       = 0;
    constexpr int32 OffLayout         = 4;
    constexpr int32 OffCount          = 8;
    constexpr int32 OffCasts          = 16;
    constexpr int32 MaxCasts          = 4;
    constexpr int32 MaxTargets        = 8;
    constexpr int32 OffCaster         = 16;
    constexpr int32 ParticipantStride = 352;
    constexpr int32 CastStride        = OffCaster + (1 + MaxTargets) * ParticipantStride;
    constexpr int32 SectionSize       = OffCasts + MaxCasts * CastStride;

    constexpr int32 CastPhase       = 0;
    constexpr int32 CastTargetCount = 1;
    constexpr int32 CastMagicId     = 4;
    constexpr int32 CastCounter     = 8;

    constexpr int32 ParticipantChr       = 0;
    constexpr int32 ParticipantHasActor  = 1;
    constexpr int32 ParticipantSlot      = 2;
    constexpr int32 ParticipantMatrix    = 16;
    constexpr int32 ParticipantPoints    = 80;
    constexpr int32 PointStride          = 12;

    template <typename T>
    T ReadAt(const TArray<uint8>& Bytes, int32 Offset)
    {
        T Value;
        FMemory::Memcpy(&Value, Bytes.GetData() + Offset, sizeof(T));
        return Value;
    }

    bool IsPhase(uint8 Phase)
    {
        return Phase >= static_cast<uint8>(EFFXSpellPhase::Start) && Phase <= static_cast<uint8>(EFFXSpellPhase::Finish);
    }
}

bool FFXSpellCastChannel::TryRead(TArray<FFFXSpellCast>& Out)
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

bool FFXSpellCastChannel::Decode(TArray<FFFXSpellCast>& Out)
{
    const uint32 Layout = ReadAt<uint32>(Copy, OffLayout);
    if (Layout != LayoutVersion)
    {
        ReportLayout(FString::Printf(TEXT("layout %u, expected %u"), Layout, LayoutVersion));
        return false;
    }

    const uint32 Count = ReadAt<uint32>(Copy, OffCount);
    if (Count > MaxCasts)
    {
        ReportLayout(FString::Printf(TEXT("%u casts"), Count));
        return false;
    }

    Out.SetNum(Count);
    for (uint32 Index = 0; Index < Count; ++Index)
    {
        const int32 At          = OffCasts + static_cast<int32>(Index) * CastStride;
        const uint8 Phase       = ReadAt<uint8>(Copy, At + CastPhase);
        const uint8 TargetCount = ReadAt<uint8>(Copy, At + CastTargetCount);
        if (!IsPhase(Phase) || TargetCount > MaxTargets)
        {
            ReportLayout(FString::Printf(TEXT("phase %u with %u targets"), Phase, TargetCount));
            return false;
        }

        FFFXSpellCast& Cast = Out[Index];
        Cast.MagicId = ReadAt<int32>(Copy, At + CastMagicId);
        Cast.Phase   = static_cast<EFFXSpellPhase>(Phase);
        Cast.Counter = ReadAt<int32>(Copy, At + CastCounter);
        ReadParticipant(At + OffCaster, Cast.Caster);

        Cast.Targets.SetNum(TargetCount);
        for (int32 Target = 0; Target < TargetCount; ++Target)
        {
            ReadParticipant(At + OffCaster + (1 + Target) * ParticipantStride, Cast.Targets[Target]);
        }
    }
    return true;
}

void FFXSpellCastChannel::ReadParticipant(int32 At, FFFXSpellParticipant& Out) const
{
    Out.Chr       = ReadAt<uint8>(Copy, At + ParticipantChr);
    Out.bHasActor = ReadAt<uint8>(Copy, At + ParticipantHasActor) != 0;
    Out.ActorSlot = Out.bHasActor ? int32(ReadAt<uint16>(Copy, At + ParticipantSlot)) : INDEX_NONE;
    for (int32 Row = 0; Row < 4; ++Row)
    {
        for (int32 Column = 0; Column < 4; ++Column)
        {
            Out.RenderMatrix.M[Row][Column] = ReadAt<float>(Copy, At + ParticipantMatrix + (Row * 4 + Column) * static_cast<int32>(sizeof(float)));
        }
    }
    for (int32 Point = 0; Point < FFXModelPoints::Count; ++Point)
    {
        Out.Points[Point] = FVector(ReadAt<FVector3f>(Copy, At + ParticipantPoints + Point * PointStride));
    }
}

void FFXSpellCastChannel::ReportLayout(const FString& Problem)
{
    if (bReportedLayout) return;
    bReportedLayout = true;
    UE_LOG(LogTemp, Error, TEXT("[spells] %s holds %s; rebuild the mod and the plugin together. No spell is spawned."),
           SectionName, *Problem);
}
