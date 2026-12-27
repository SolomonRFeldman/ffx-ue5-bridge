#include "Channels/Format/FFXValueDecoder.h"

#include "Channels/Format/FFXValueBytes.h"
#include "UObject/UnrealType.h"

namespace
{
    template <typename TSent>
    void Store(TSent Value, EFFXValueKind Wanted, void* Out)
    {
        switch (Wanted)
        {
        case EFFXValueKind::Int8:   *static_cast<int8*>(Out)   = static_cast<int8>(Value); break;
        case EFFXValueKind::UInt8:  *static_cast<uint8*>(Out)  = static_cast<uint8>(Value); break;
        case EFFXValueKind::Int16:  *static_cast<int16*>(Out)  = static_cast<int16>(Value); break;
        case EFFXValueKind::UInt16: *static_cast<uint16*>(Out) = static_cast<uint16>(Value); break;
        case EFFXValueKind::Int32:  *static_cast<int32*>(Out)  = static_cast<int32>(Value); break;
        case EFFXValueKind::UInt32: *static_cast<uint32*>(Out) = static_cast<uint32>(Value); break;
        case EFFXValueKind::Int64:  *static_cast<int64*>(Out)  = static_cast<int64>(Value); break;
        case EFFXValueKind::UInt64: *static_cast<uint64*>(Out) = static_cast<uint64>(Value); break;
        case EFFXValueKind::Float:  *static_cast<float*>(Out)  = static_cast<float>(Value); break;
        case EFFXValueKind::Double: *static_cast<double*>(Out) = static_cast<double>(Value); break;
        default: checkNoEntry();
        }
    }

    void Convert(FFFXValueReader& Reader, EFFXValueKind Sent, EFFXValueKind Wanted, void* Out)
    {
        switch (Sent)
        {
        case EFFXValueKind::Int8:   Store(Reader.Number<int8>(), Wanted, Out); break;
        case EFFXValueKind::UInt8:  Store(Reader.Number<uint8>(), Wanted, Out); break;
        case EFFXValueKind::Int16:  Store(Reader.Number<int16>(), Wanted, Out); break;
        case EFFXValueKind::UInt16: Store(Reader.Number<uint16>(), Wanted, Out); break;
        case EFFXValueKind::Int32:  Store(Reader.Number<int32>(), Wanted, Out); break;
        case EFFXValueKind::UInt32: Store(Reader.Number<uint32>(), Wanted, Out); break;
        case EFFXValueKind::Int64:  Store(Reader.Number<int64>(), Wanted, Out); break;
        case EFFXValueKind::UInt64: Store(Reader.Number<uint64>(), Wanted, Out); break;
        case EFFXValueKind::Float:  Store(Reader.Number<float>(), Wanted, Out); break;
        case EFFXValueKind::Double: Store(Reader.Number<double>(), Wanted, Out); break;
        default: checkNoEntry();
        }
    }

    // Bot: An enum's number, whose type may be narrower here than where it's sent.
    void ConvertEnum(FFFXValueReader& Reader, EFFXValueKind Sent, EFFXValueKind Wanted, const FString& Path, void* Out)
    {
        uint64 Read = 0;
        Convert(Reader, Sent, Sent == EFFXValueKind::UInt64 ? EFFXValueKind::UInt64 : EFFXValueKind::Int64, &Read);
        Store(Read, Wanted, Out);

        uint64 Kept = 0;
        FFFXValueReader Stored(MakeArrayView(static_cast<const uint8*>(Out), FFXValueKinds::SizeOf(Wanted)));
        Convert(Stored, Wanted, EFFXValueKind::Int64, &Kept);
        const bool bSignKept = (Sent == EFFXValueKind::UInt64) == (Wanted == EFFXValueKind::UInt64) || static_cast<int64>(Read) >= 0;
        if (Kept != Read || !bSignKept) Reader.Refuse(FString::Printf(TEXT("%s is an enum too small here for %lld"), *Path, static_cast<int64>(Read)));
    }

    void Skip(FFFXValueReader& Reader, const FFFXValueShape& Shape)
    {
        if (const int32 Fixed = Shape.FixedSize())
        {
            Reader.Take(Fixed);
            return;
        }
        if (Shape.Kind == EFFXValueKind::Text)
        {
            Reader.Take(Reader.Number<int32>());
            return;
        }
        if (Shape.Kind == EFFXValueKind::Struct)
        {
            for (const FFFXValueShape::FField& Field : Shape.Fields) Skip(Reader, *Field.Shape);
            return;
        }
        const int64 Count = Reader.Count();
        if (const int32 Fixed = Shape.Element->FixedSize()) Reader.Take(Count * Fixed);
        else for (int64 Index = 0; Index < Count && Reader.IsWhole(); ++Index) Skip(Reader, *Shape.Element);
    }
}

TSharedPtr<const FFFXValueDecoder> FFFXValueDecoder::Make(const FFFXValueShape& Sent, const UScriptStruct& Wanted, FString& OutError)
{
    const FString Name = Wanted.GetStructCPPName();
    if (Sent.Kind != EFFXValueKind::Struct)
    {
        OutError = FString::Printf(TEXT("%s is a struct here but %s where it's sent"), *Name, *Sent.Describe());
        return nullptr;
    }
    const TSharedRef<FFFXValueDecoder> Decoder = MakeShared<FFFXValueDecoder>();
    return Decoder->AddStruct(Sent, Wanted, 0, Name, OutError) ? Decoder.ToSharedPtr() : nullptr;
}

bool FFFXValueDecoder::AddStruct(const FFFXValueShape& Sent, const UScriptStruct& Wanted, int32 Offset, const FString& Path, FString& OutError)
{
    TArray<const FProperty*> Missing;
    for (TFieldIterator<FProperty> Property(&Wanted); Property; ++Property) Missing.Add(*Property);

    for (const FFFXValueShape::FField& Field : Sent.Fields)
    {
        const int32 Index = Missing.IndexOfByPredicate([&Field](const FProperty* Property) { return FFXValueKinds::IsNamed(*Property, Field); });
        if (Index == INDEX_NONE)
        {
            AddSkip(Field.Shape);
            continue;
        }
        const FProperty& Property = *Missing[Index];
        Missing.RemoveAt(Index);
        if (!AddValue(*Field.Shape, Property, Offset + Property.GetOffset_ForInternal(), Path + TEXT(".") + Property.GetAuthoredName(), OutError)) return false;
    }
    if (Missing.IsEmpty()) return true;

    OutError = FString::Printf(TEXT("%s asks for %s, which isn't sent"), *Path,
        *FString::JoinBy(Missing, TEXT(", "), [](const FProperty* Property) { return Property->GetAuthoredName(); }));
    return false;
}

bool FFFXValueDecoder::AddValue(const FFFXValueShape& Sent, const FProperty& Wanted, int32 Offset, const FString& Path, FString& OutError)
{
    if (Wanted.ArrayDim == 1)
    {
        const TOptional<EFFXValueKind> Kind = FFXValueKinds::SimpleKindOf(Wanted);
        if (Kind && FFXValueKinds::Fits(Sent.Kind, *Kind))
        {
            if (*Kind == EFFXValueKind::Bool)      Steps.Add({ .Kind = EStep::Bool, .Offset = Offset, .Bool = CastField<FBoolProperty>(&Wanted) });
            else if (*Kind == EFFXValueKind::Text) Steps.Add({ .Kind = EStep::Text, .Offset = Offset });
            else if (*Kind == Sent.Kind)           AddCopy(Offset, FFXValueKinds::SizeOf(*Kind));
            else                                   Steps.Add({ .Kind = EStep::Convert, .Offset = Offset, .Sent = Sent.Kind, .Wanted = *Kind });
            return true;
        }
        if (FFXValueKinds::IsEnum(Wanted) && FFXValueKinds::IsInteger(Sent.Kind))
        {
            Steps.Add({ .Kind = EStep::Enum, .Offset = Offset, .Sent = Sent.Kind, .Wanted = *Kind, .Path = Path });
            return true;
        }
        const FStructProperty* Struct = CastField<FStructProperty>(&Wanted);
        if (Struct && Sent.Kind == EFFXValueKind::Struct) return AddStruct(Sent, *Struct->Struct, Offset, Path, OutError);

        const FArrayProperty* Array = CastField<FArrayProperty>(&Wanted);
        if (Array && Sent.Kind == EFFXValueKind::List)
        {
            const TSharedRef<FFFXValueDecoder> Element = MakeShared<FFFXValueDecoder>();
            if (!Element->AddValue(*Sent.Element, *Array->Inner, 0, Path + TEXT("[]"), OutError)) return false;
            Steps.Add({ .Kind = EStep::List, .Offset = Offset, .Size = Sent.Element->FixedSize(), .Array = Array, .Element = Element });
            return true;
        }
    }
    OutError = FString::Printf(TEXT("%s is %s here but %s where it's sent"), *Path, *Wanted.GetCPPType(), *Sent.Describe());
    return false;
}

void FFFXValueDecoder::AddCopy(int32 Offset, int32 Size)
{
    if (!Steps.IsEmpty() && Steps.Last().Kind == EStep::Copy && Steps.Last().Offset + Steps.Last().Size == Offset) Steps.Last().Size += Size;
    else Steps.Add({ .Kind = EStep::Copy, .Offset = Offset, .Size = Size });
}

void FFFXValueDecoder::AddSkip(const TSharedPtr<const FFFXValueShape>& Shape)
{
    const int32 Fixed = Shape->FixedSize();
    if (Fixed == 0) Steps.Add({ .Kind = EStep::SkipValue, .Skipped = Shape });
    else if (!Steps.IsEmpty() && Steps.Last().Kind == EStep::SkipBytes) Steps.Last().Size += Fixed;
    else Steps.Add({ .Kind = EStep::SkipBytes, .Size = Fixed });
}

bool FFFXValueDecoder::Decode(FFFXValueReader& Reader, void* Out) const
{
    for (const FStep& Step : Steps)
    {
        uint8* At = static_cast<uint8*>(Out) + Step.Offset;
        switch (Step.Kind)
        {
        case EStep::Copy:
            if (const uint8* Bytes = Reader.Take(Step.Size)) FMemory::Memcpy(At, Bytes, Step.Size);
            break;
        case EStep::Convert:
            Convert(Reader, Step.Sent, Step.Wanted, At);
            break;
        case EStep::Enum:
            ConvertEnum(Reader, Step.Sent, Step.Wanted, Step.Path, At);
            break;
        case EStep::Bool:
            Step.Bool->SetPropertyValue(At, Reader.Number<uint8>() != 0);
            break;
        case EStep::Text:
            *reinterpret_cast<FString*>(At) = Reader.Text();
            break;
        case EStep::List:
            DecodeList(Step, Reader, At);
            break;
        case EStep::SkipBytes:
            Reader.Take(Step.Size);
            break;
        case EStep::SkipValue:
            Skip(Reader, *Step.Skipped);
            break;
        }
    }
    return Reader.IsWhole();
}

void FFFXValueDecoder::DecodeList(const FStep& Step, FFFXValueReader& Reader, void* Out) const
{
    FScriptArrayHelper Array(Step.Array, Out);
    const int32 Count = Reader.Count();
    Array.Resize(Count);
    if (Count == 0) return;

    const TArray<FStep>& Inner = Step.Element->Steps;
    const int32 Stride = Step.Array->Inner->GetElementSize();
    const bool bAlike = Inner.Num() == 1 && Inner[0].Kind == EStep::Copy && Inner[0].Size == Stride && Step.Size == Stride;
    if (bAlike)
    {
        const int64 Size = static_cast<int64>(Count) * Stride;
        if (const uint8* Bytes = Reader.Take(Size)) FMemory::Memcpy(Array.GetRawPtr(), Bytes, Size);
        return;
    }
    for (int32 Index = 0; Index < Count && Reader.IsWhole(); ++Index) Step.Element->Decode(Reader, Array.GetRawPtr(Index));
}
