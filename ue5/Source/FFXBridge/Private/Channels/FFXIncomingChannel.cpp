#include "Channels/FFXIncomingChannel.h"

#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueDecoder.h"
#include "Channels/Format/FFXValueText.h"

namespace
{
    constexpr int32 CopyAttempts = 4;

    const TCHAR* DescribeKind(EFFXChannelKind Kind)
    {
        switch (Kind)
        {
        case EFFXChannelKind::State:   return TEXT("state");
        case EFFXChannelKind::Store:   return TEXT("a store");
        case EFFXChannelKind::Moments: return TEXT("moments");
        default:                       return TEXT("messages");
        }
    }
}

FFFXIncomingChannel::FFFXIncomingChannel(const FString& InName, uint32 InSession)
    : Name(InName)
    , Session(InSession)
    , Section(FFXChannelLayout::SectionName(InSession, InName), FFXChannelLayout::Version)
    , Store(FFXChannelLayout::StoreName(InSession, InName))
{
}

bool FFFXIncomingChannel::Refresh()
{
    if (!bOpen && !Section.Open()) return false;
    bOpen = true;

    if (Section.Refresh() != FFXGenerationalSection::EChange::None) ReadShape();
    if (!Shape) return false;

    if (Kind != EFFXChannelKind::Store) CopyValue();
    else if (bStoreOpen) Store.Refresh();
    else bStoreOpen = Store.Open();
    return true;
}

void FFFXIncomingChannel::ReadShape()
{
    const FFXSharedMemoryChannel& In = Section.Current();
    const int32 Length = static_cast<int32>(In.ReadUInt32(FFXChannelLayout::OffShapeLength));
    OffValue = FFXChannelLayout::OffShape + Length;
    Kind = static_cast<EFFXChannelKind>(In.ReadUInt32(FFXChannelLayout::OffKind));
    if (Shape) return;

    FFFXValueReader Reader(TConstArrayView<uint8>(In.BytesAt(FFXChannelLayout::OffShape), Length));
    Shape = FFFXValueShape::Read(Reader);
    if (!Shape) FailOnce(TEXT("its field names and types can't be read"));
}

void FFFXIncomingChannel::CopyValue()
{
    const FFXSharedMemoryChannel& In = Section.Current();
    for (int32 Attempt = 0; Attempt < CopyAttempts; ++Attempt)
    {
        const uint32 Before = In.ReadUInt32(FFXChannelLayout::OffSequence);
        if (Before == Sequence) return;
        if ((Before & 1) != 0) continue;

        FPlatformMisc::MemoryBarrier();
        const uint32 Length = In.ReadUInt32(FFXChannelLayout::OffLength);
        const uint32 SentStamp = In.ReadUInt32(FFXChannelLayout::OffStamp);
        const bool bSent = Length != FFXChannelLayout::NoValue;
        Value.SetNumUninitialized(bSent ? Length : 0, EAllowShrinking::No);
        In.ReadBytes(OffValue, Value.GetData(), Value.Num());
        FPlatformMisc::MemoryBarrier();
        if (In.ReadUInt32(FFXChannelLayout::OffSequence) != Before) continue;

        Sequence = Before;
        Stamp = SentStamp;
        bHasValue = bSent;
        return;
    }
}

const FFFXValueDecoder* FFFXIncomingChannel::DecoderFor(EFFXChannelKind Wanted, const UScriptStruct& Struct)
{
    if (Kind != Wanted)
    {
        FailOnce(FString::Printf(TEXT("it holds %s, not %s"), DescribeKind(Kind), DescribeKind(Wanted)));
        return nullptr;
    }
    if (const FDecoder* Known = Decoders.FindByPredicate([&Struct](const FDecoder& Each) { return Each.Struct == &Struct; })) return Known->Decoder.Get();

    FString Error;
    const TSharedPtr<const FFFXValueDecoder> Decoder = FFFXValueDecoder::Make(*Shape, Struct, Error);
    if (!Decoder) FailOnce(Error);
    Decoders.Add({ &Struct, Decoder });
    return Decoder.Get();
}

bool FFFXIncomingChannel::Decode(const FFFXValueDecoder& Decoder, FFFXValueReader& Reader, void* Out)
{
    if (Decoder.Decode(Reader, Out)) return true;
    FailOnce(TEXT("a value is shorter than its fields"));
    return false;
}

bool FFFXIncomingChannel::ReadState(const UScriptStruct& Struct, void* Out)
{
    const FFFXValueDecoder* Decoder = Shape ? DecoderFor(EFFXChannelKind::State, Struct) : nullptr;
    if (!Decoder || !bHasValue) return false;

    FFFXValueReader Reader(Value);
    return Decode(*Decoder, Reader, Out);
}

int32 FFFXIncomingChannel::ReadMoments(uint32 FrameId, const UScriptStruct& Struct, TFunctionRef<void*(int32)> Resize)
{
    const FFFXValueDecoder* Decoder = Shape ? DecoderFor(EFFXChannelKind::Moments, Struct) : nullptr;
    if (!Decoder || !bHasValue || Stamp != FrameId) return 0;

    FFFXValueReader Reader(Value);
    const int32 Count = Reader.Count();
    uint8* Out = static_cast<uint8*>(Resize(Count));
    for (int32 Index = 0; Index < Count; ++Index)
    {
        if (Decode(*Decoder, Reader, Out + Index * Struct.GetStructureSize())) continue;
        Resize(Index);
        return Index;
    }
    return Count;
}

bool FFFXIncomingChannel::ReadStored(const FString& Key, const UScriptStruct& Struct, void* Out)
{
    const FFFXValueDecoder* Decoder = Shape ? DecoderFor(EFFXChannelKind::Store, Struct) : nullptr;
    TArray<uint8> Bytes;
    if (!Decoder || !bStoreOpen || !Store.Copy(Key, Bytes)) return false;

    FFFXValueReader Reader(Bytes);
    return Decode(*Decoder, Reader, Out);
}

int32 FFFXIncomingChannel::GetStoredVersion(const FString& Key) const
{
    const uint32 Version = Store.GetVersion(Key);
    if (Version == 0) return 0;

    // Bot: A restarted FFX numbers its pieces from the start again, so the number alone would hide the change.
    return static_cast<int32>(FMath::Max(HashCombineFast(Session, Version), 1u));
}

TArray<FString> FFFXIncomingChannel::GetStoredKeys() const
{
    return Store.GetKeys();
}

FString FFFXIncomingChannel::Describe()
{
    if (!Shape) return TEXT("nothing sends it");

    const FString Title = DescribeKind(Kind) + FString(TEXT(" from FFX"));
    if (Kind == EFFXChannelKind::Store)
    {
        FString Text = Title;
        for (const FString& Key : Store.GetKeys())
        {
            TArray<uint8> Bytes;
            if (!Store.Copy(Key, Bytes)) continue;
            FFFXValueReader Reader(Bytes);
            Text += FString::Printf(TEXT("\n  [%s]"), *Key) + FFXValueText::Describe(*Shape, Reader, 2);
        }
        return Text;
    }
    if (!bHasValue) return Title + TEXT(", nothing sent");

    FFFXValueReader Reader(Value);
    if (Kind == EFFXChannelKind::State) return Title + FFXValueText::Describe(*Shape, Reader, 1);

    const int32 Count = Reader.Count();
    FString Text = Title + FString::Printf(TEXT(", %d in update %u"), Count, Stamp);
    for (int32 Index = 0; Index < Count; ++Index) Text += FString::Printf(TEXT("\n  [%d]"), Index) + FFXValueText::Describe(*Shape, Reader, 2);
    return Text;
}

void FFFXIncomingChannel::FailOnce(const FString& Reason)
{
    bool bKnown = false;
    Failures.Add(Reason, &bKnown);
    if (!bKnown) UE_LOG(LogTemp, Error, TEXT("[channels] can't read '%s' from FFX: %s"), *Name, *Reason);
}
