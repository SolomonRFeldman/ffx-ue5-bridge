#include "Channels/Format/FFXValueShape.h"

#include "Channels/Format/FFXValueBytes.h"
#include "UObject/UnrealType.h"

namespace
{
    TSharedPtr<const FFFXValueShape> ShapeOf(const FProperty& Property, FString& OutError);

    TSharedPtr<const FFFXValueShape> ShapeOfStruct(const UScriptStruct& Struct, FString& OutError)
    {
        const TSharedRef<FFFXValueShape> Shape = MakeShared<FFFXValueShape>();
        for (TFieldIterator<FProperty> Property(&Struct); Property; ++Property)
        {
            const TSharedPtr<const FFFXValueShape> Field = ShapeOf(**Property, OutError);
            if (!Field) return nullptr;
            Shape->Fields.Add({ Property->GetAuthoredName(), Field });
        }
        if (!Shape->Fields.IsEmpty()) return Shape;

        OutError = FString::Printf(TEXT("%s has no properties to send"), *Struct.GetName());
        return nullptr;
    }

    TSharedPtr<const FFFXValueShape> ShapeOf(const FProperty& Property, FString& OutError)
    {
        if (Property.ArrayDim == 1)
        {
            if (const TOptional<EFFXValueKind> Kind = FFXValueKinds::SimpleKindOf(Property))
            {
                const TSharedRef<FFFXValueShape> Shape = MakeShared<FFFXValueShape>();
                Shape->Kind = *Kind;
                return Shape;
            }
            if (const FStructProperty* Struct = CastField<FStructProperty>(&Property)) return ShapeOfStruct(*Struct->Struct, OutError);
            if (const FArrayProperty* Array = CastField<FArrayProperty>(&Property))
            {
                const TSharedRef<FFFXValueShape> Shape = MakeShared<FFFXValueShape>();
                Shape->Kind = EFFXValueKind::List;
                Shape->Element = ShapeOf(*Array->Inner, OutError);
                return Shape->Element ? Shape.ToSharedPtr() : nullptr;
            }
        }
        OutError = FString::Printf(TEXT("%s is a %s, which can't be sent; use numbers, bools, enums, strings, arrays and structs of them"),
            *Property.GetAuthoredName(), *Property.GetCPPType());
        return nullptr;
    }
}

TSharedPtr<const FFFXValueShape> FFFXValueShape::Of(const UScriptStruct& Struct, FString& OutError)
{
    return ShapeOfStruct(Struct, OutError);
}

TSharedPtr<const FFFXValueShape> FFFXValueShape::Read(FFFXValueReader& Reader)
{
    const TSharedRef<FFFXValueShape> Shape = MakeShared<FFFXValueShape>();
    Shape->Kind = static_cast<EFFXValueKind>(Reader.Number<uint8>());
    if (Shape->Kind == EFFXValueKind::List)
    {
        Shape->Element = Read(Reader);
        return Shape->Element ? Shape.ToSharedPtr() : nullptr;
    }
    if (Shape->Kind == EFFXValueKind::Struct)
    {
        const int32 Count = Reader.Count();
        for (int32 Index = 0; Index < Count; ++Index)
        {
            FString Name = Reader.Text();
            const TSharedPtr<const FFFXValueShape> Field = Read(Reader);
            if (!Field) return nullptr;
            Shape->Fields.Add({ MoveTemp(Name), Field });
        }
    }
    const bool bKnown = Shape->Kind >= EFFXValueKind::Bool && Shape->Kind <= EFFXValueKind::Struct;
    return bKnown && Reader.IsWhole() ? Shape.ToSharedPtr() : nullptr;
}

void FFFXValueShape::Write(FFFXValueWriter& Writer) const
{
    Writer.Number(static_cast<uint8>(Kind));
    if (Element) Element->Write(Writer);
    if (Kind != EFFXValueKind::Struct) return;

    Writer.Number(Fields.Num());
    for (const FField& Field : Fields)
    {
        Writer.Text(Field.Name);
        Field.Shape->Write(Writer);
    }
}

int32 FFFXValueShape::FixedSize() const
{
    if (Kind != EFFXValueKind::Struct) return FFXValueKinds::SizeOf(Kind);

    int32 Size = 0;
    for (const FField& Field : Fields)
    {
        const int32 FieldSize = Field.Shape->FixedSize();
        if (FieldSize == 0) return 0;
        Size += FieldSize;
    }
    return Size;
}

FString FFFXValueShape::Describe() const
{
    static const TCHAR* Names[] = { TEXT("bool"), TEXT("int8"), TEXT("uint8"), TEXT("int16"), TEXT("uint16"), TEXT("int32"), TEXT("uint32"),
        TEXT("int64"), TEXT("uint64"), TEXT("float"), TEXT("double"), TEXT("text"), TEXT("list"), TEXT("struct") };
    const FString Name = Names[static_cast<int32>(Kind) - 1];
    return Element ? FString::Printf(TEXT("%s of %s"), *Name, *Element->Describe()) : Name;
}

int32 FFXValueKinds::SizeOf(EFFXValueKind Kind)
{
    switch (Kind)
    {
    case EFFXValueKind::Bool: case EFFXValueKind::Int8: case EFFXValueKind::UInt8: return 1;
    case EFFXValueKind::Int16: case EFFXValueKind::UInt16: return 2;
    case EFFXValueKind::Int32: case EFFXValueKind::UInt32: case EFFXValueKind::Float: return 4;
    case EFFXValueKind::Int64: case EFFXValueKind::UInt64: case EFFXValueKind::Double: return 8;
    default: return 0;
    }
}

namespace
{
    struct FExactIntegers
    {
        int32 Bits;
        bool bSigned;
    };

    // Bot: The bits of magnitude a kind holds every integer of, and whether it has negative ones.
    FExactIntegers ExactIntegersOf(EFFXValueKind Kind)
    {
        switch (Kind)
        {
        case EFFXValueKind::Int8:   return { 7, true };
        case EFFXValueKind::UInt8:  return { 8, false };
        case EFFXValueKind::Int16:  return { 15, true };
        case EFFXValueKind::UInt16: return { 16, false };
        case EFFXValueKind::Int32:  return { 31, true };
        case EFFXValueKind::UInt32: return { 32, false };
        case EFFXValueKind::Int64:  return { 63, true };
        case EFFXValueKind::UInt64: return { 64, false };
        case EFFXValueKind::Float:  return { 24, true };
        default:                    return { 53, true };
        }
    }
}

bool FFXValueKinds::Fits(EFFXValueKind Sent, EFFXValueKind Wanted)
{
    if (Sent == Wanted) return true;
    if (Sent == EFFXValueKind::Float || Sent == EFFXValueKind::Double) return Wanted == EFFXValueKind::Float || Wanted == EFFXValueKind::Double;

    const auto IsNumber = [](EFFXValueKind Kind) { return Kind >= EFFXValueKind::Int8 && Kind <= EFFXValueKind::Double; };
    if (!IsNumber(Sent) || !IsNumber(Wanted)) return false;

    const FExactIntegers From = ExactIntegersOf(Sent);
    const FExactIntegers To = ExactIntegersOf(Wanted);
    return From.Bits <= To.Bits && (To.bSigned || !From.bSigned);
}

bool FFXValueKinds::IsInteger(EFFXValueKind Kind)
{
    return Kind >= EFFXValueKind::Int8 && Kind <= EFFXValueKind::UInt64;
}

bool FFXValueKinds::IsEnum(const FProperty& Property)
{
    const FByteProperty* Byte = CastField<FByteProperty>(&Property);
    return Property.IsA<FEnumProperty>() || (Byte && Byte->Enum);
}

TOptional<EFFXValueKind> FFXValueKinds::SimpleKindOf(const FProperty& Property)
{
    if (const FEnumProperty* Enum = CastField<FEnumProperty>(&Property)) return SimpleKindOf(*Enum->GetUnderlyingProperty());
    if (Property.IsA<FBoolProperty>())   return EFFXValueKind::Bool;
    if (Property.IsA<FInt8Property>())   return EFFXValueKind::Int8;
    if (Property.IsA<FByteProperty>())   return EFFXValueKind::UInt8;
    if (Property.IsA<FInt16Property>())  return EFFXValueKind::Int16;
    if (Property.IsA<FUInt16Property>()) return EFFXValueKind::UInt16;
    if (Property.IsA<FIntProperty>())    return EFFXValueKind::Int32;
    if (Property.IsA<FUInt32Property>()) return EFFXValueKind::UInt32;
    if (Property.IsA<FInt64Property>())  return EFFXValueKind::Int64;
    if (Property.IsA<FUInt64Property>()) return EFFXValueKind::UInt64;
    if (Property.IsA<FFloatProperty>())  return EFFXValueKind::Float;
    if (Property.IsA<FDoubleProperty>()) return EFFXValueKind::Double;
    if (Property.IsA<FStrProperty>())    return EFFXValueKind::Text;
    return {};
}

bool FFXValueKinds::IsNamed(const FProperty& Property, const FFFXValueShape::FField& Field)
{
    const FString Name = Property.GetAuthoredName();
    if (Name.Equals(Field.Name, ESearchCase::IgnoreCase)) return true;
    return Property.IsA<FBoolProperty>() && Name.Equals(TEXT("b") + Field.Name, ESearchCase::IgnoreCase);
}
