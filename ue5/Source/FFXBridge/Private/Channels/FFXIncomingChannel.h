#pragma once

#include "Channels/FFXMirrorStore.h"
#include "Channels/FFXChannelLayout.h"
#include "FFXGenerationalSection.h"

class FFFXValueDecoder;
class FFFXValueReader;
class UScriptStruct;
struct FFFXValueShape;

// Bot: One channel FFX sends, as UE5 last copied it. The copy is what UE5 reads, so FFX can run on.
class FFFXIncomingChannel
{
public:
    FFFXIncomingChannel(const FString& InName, uint32 Session);

    // Bot: Copies what FFX has sent since. False while FFX hasn't opened the channel.
    bool Refresh();

    // Bot: Whether its memory was found, though FFX may have been replacing it.
    bool IsOpen() const { return bOpen; }

    bool ReadState(const UScriptStruct& Struct, void* Out);

    // Bot: What happened in the update numbered FrameId, in order, into the room Resize makes for that many.
    int32 ReadMoments(uint32 FrameId, const UScriptStruct& Struct, TFunctionRef<void*(int32)> Resize);

    bool ReadStored(const FString& Key, const UScriptStruct& Struct, void* Out);
    int32 GetStoredVersion(const FString& Key) const;
    TArray<FString> GetStoredKeys() const;

    FString Describe();

private:
    void ReadShape();
    void CopyValue();

    // Bot: Null, with one error in the log, when the channel is another kind or its shape doesn't fill the struct.
    const FFFXValueDecoder* DecoderFor(EFFXChannelKind Wanted, const UScriptStruct& Struct);
    bool Decode(const FFFXValueDecoder& Decoder, FFFXValueReader& Reader, void* Out);
    void FailOnce(const FString& Reason);

    struct FDecoder
    {
        TWeakObjectPtr<const UScriptStruct> Struct;
        TSharedPtr<const FFFXValueDecoder> Decoder;
    };

    FString Name;
    uint32 Session = 0;
    FFXGenerationalSection Section;
    FFXMirrorStore Store;
    bool bOpen = false;
    bool bStoreOpen = false;

    EFFXChannelKind Kind = EFFXChannelKind::State;
    TSharedPtr<const FFFXValueShape> Shape;
    int32 OffValue = 0;

    uint32 Sequence = 0;
    uint32 Stamp = 0;
    bool bHasValue = false;
    TArray<uint8> Value;

    TArray<FDecoder> Decoders;
    TSet<FString> Failures;
};
