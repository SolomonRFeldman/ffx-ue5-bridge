#include "Channels/FFXChannelSectionReader.h"

namespace
{
    constexpr int32 CopyAttempts = 4;
}

FFFXChannelSectionReader::FFFXChannelSectionReader(uint32 Session, const FString& Name)
    : Section(FFXChannelLayout::SectionName(Session, Name), FFXChannelLayout::Version)
{
}

bool FFFXChannelSectionReader::Refresh()
{
    if (!bFound && !Section.Open()) return false;
    bFound = true;

    const bool bReplaced = Section.Refresh() != FFXGenerationalSection::EChange::None;
    const FFXSharedMemoryChannel& In = Section.Current();
    if (!In.IsOpen()) return false;
    if (!bReplaced) return true;

    Kind = static_cast<EFFXChannelKind>(In.ReadUInt32(FFXChannelLayout::OffKind));
    Shape.SetNumUninitialized(In.ReadUInt32(FFXChannelLayout::OffShapeLength));
    In.ReadBytes(FFXChannelLayout::OffShape, Shape.GetData(), Shape.Num());
    return true;
}

bool FFFXChannelSectionReader::TryRead(FFFXSentValue& Sent) const
{
    const FFXSharedMemoryChannel& In = Section.Current();
    for (int32 Attempt = 0; Attempt < CopyAttempts; ++Attempt)
    {
        const uint32 Before = In.ReadUInt32(FFXChannelLayout::OffSequence);
        if (Before == Taken) return false;
        if ((Before & 1) != 0) continue;

        FPlatformMisc::MemoryBarrier();
        const uint32 Length = In.ReadUInt32(FFXChannelLayout::OffLength);
        Sent.Send = In.ReadUInt32(FFXChannelLayout::OffSend);
        Sent.Receiver = In.ReadUInt32(FFXChannelLayout::OffReceiver);
        Sent.bHasValue = Length != FFXChannelLayout::NoValue;
        Sent.Bytes.SetNumUninitialized(Sent.bHasValue ? Length : 0, EAllowShrinking::No);
        In.ReadBytes(FFXChannelLayout::OffShape + Shape.Num(), Sent.Bytes.GetData(), Sent.Bytes.Num());
        FPlatformMisc::MemoryBarrier();
        if (In.ReadUInt32(FFXChannelLayout::OffSequence) != Before) continue;

        Sent.Sequence = Before;
        return true;
    }
    return false;
}
