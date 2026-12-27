#pragma once

#include "Channels/Format/FFXValueShape.h"

class FArrayProperty;
class FBoolProperty;

// Bot: Fills one struct from values of one sent shape. Names are matched once, into steps that run in the order sent;
// neighbours laid out alike on both sides become one copy.
class FFFXValueDecoder
{
public:
    // Bot: Null, with OutError, when the struct asks for a field that isn't sent, or is sent as another type.
    static TSharedPtr<const FFFXValueDecoder> Make(const FFFXValueShape& Sent, const UScriptStruct& Wanted, FString& OutError);

    // Bot: False when the bytes run out.
    bool Decode(FFFXValueReader& Reader, void* Out) const;

private:
    enum class EStep : uint8 { Copy, Convert, Enum, Bool, Text, List, SkipBytes, SkipValue };

    struct FStep
    {
        EStep Kind = EStep::Copy;
        int32 Offset = 0;
        int32 Size = 0;
        EFFXValueKind Sent = EFFXValueKind::Bool;
        EFFXValueKind Wanted = EFFXValueKind::Bool;
        const FBoolProperty* Bool = nullptr;
        const FArrayProperty* Array = nullptr;
        TSharedPtr<const FFFXValueDecoder> Element;
        TSharedPtr<const FFFXValueShape> Skipped;
        FString Path = FString();
    };

    bool AddStruct(const FFFXValueShape& Sent, const UScriptStruct& Wanted, int32 Offset, const FString& Path, FString& OutError);
    bool AddValue(const FFFXValueShape& Sent, const FProperty& Wanted, int32 Offset, const FString& Path, FString& OutError);
    void AddCopy(int32 Offset, int32 Size);
    void AddSkip(const TSharedPtr<const FFFXValueShape>& Shape);

    void DecodeList(const FStep& Step, FFFXValueReader& Reader, void* Out) const;

    TArray<FStep> Steps;
};
