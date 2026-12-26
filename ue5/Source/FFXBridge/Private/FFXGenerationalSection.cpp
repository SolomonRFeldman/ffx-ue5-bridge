#include "FFXGenerationalSection.h"

namespace
{
    constexpr int32 OffLayoutVersion = 0;
    constexpr int32 OffSession       = 4;
    constexpr int32 OffGeneration    = 8;
    constexpr int32 AnchorSize       = 16;
}

FFXGenerationalSection::FFXGenerationalSection(const FString& InName, uint32 InLayoutVersion)
    : Name(InName)
    , LayoutVersion(InLayoutVersion)
{
}

bool FFXGenerationalSection::Open()
{
    if (!Anchor.OpenExisting(*Name, AnchorSize)) return false;
    if (IsLayoutCurrent()) return true;

    Anchor.Close();
    return false;
}

FFXGenerationalSection::EChange FFXGenerationalSection::Refresh()
{
    const uint32 AnchorSession    = Anchor.ReadUInt32(OffSession);
    const uint32 AnchorGeneration = Anchor.ReadUInt32(OffGeneration);
    if (AnchorGeneration == 0 || (AnchorSession == Session && AnchorGeneration == Generation)) return EChange::None;

    const bool bNewSession = AnchorSession != Session;
    if (bNewSession && AnchorSession == RejectedSession) return EChange::None;
    if (bNewSession && !IsLayoutCurrent())
    {
        RejectedSession = AnchorSession;
        return EChange::None;
    }

    // Bot: Size 0 maps the whole section. One already replaced is gone, and a later Refresh finds its successor.
    FFXSharedMemoryChannel& Next = Sections[1 - CurrentIndex];
    Next.Close();
    if (!Next.OpenExisting(*FString::Printf(TEXT("%s_%u_%u"), *Name, AnchorSession, AnchorGeneration), 0)) return EChange::None;

    if (bNewSession) Sections[CurrentIndex].Close();
    CurrentIndex = 1 - CurrentIndex;
    Session      = AnchorSession;
    Generation   = AnchorGeneration;
    return bNewSession ? EChange::NewSession : EChange::NewGeneration;
}

bool FFXGenerationalSection::IsLayoutCurrent() const
{
    const uint32 Layout = Anchor.ReadUInt32(OffLayoutVersion);
    if (Layout == LayoutVersion) return true;

    UE_LOG(LogTemp, Error, TEXT("[generational-section] %s layout %u, expected %u; is the mod running and current?"), *Name, Layout, LayoutVersion);
    return false;
}
