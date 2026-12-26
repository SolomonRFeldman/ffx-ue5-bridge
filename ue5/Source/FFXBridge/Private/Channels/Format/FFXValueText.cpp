#include "Channels/Format/FFXValueText.h"

#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueShape.h"

namespace
{
    constexpr int32 ShownElements = 40;

    FString DescribeSimple(EFFXValueKind Kind, FFFXValueReader& Reader)
    {
        switch (Kind)
        {
        case EFFXValueKind::Bool:   return Reader.Number<uint8>() ? TEXT("true") : TEXT("false");
        case EFFXValueKind::Int8:   return LexToString(Reader.Number<int8>());
        case EFFXValueKind::UInt8:  return LexToString(Reader.Number<uint8>());
        case EFFXValueKind::Int16:  return LexToString(Reader.Number<int16>());
        case EFFXValueKind::UInt16: return LexToString(Reader.Number<uint16>());
        case EFFXValueKind::Int32:  return LexToString(Reader.Number<int32>());
        case EFFXValueKind::UInt32: return LexToString(Reader.Number<uint32>());
        case EFFXValueKind::Int64:  return LexToString(Reader.Number<int64>());
        case EFFXValueKind::UInt64: return LexToString(Reader.Number<uint64>());
        case EFFXValueKind::Float:  return FString::SanitizeFloat(Reader.Number<float>());
        case EFFXValueKind::Double: return FString::SanitizeFloat(Reader.Number<double>());
        case EFFXValueKind::Text:   return FString::Printf(TEXT("\"%s\""), *Reader.Text());
        default: return FString();
        }
    }
}

FString FFXValueText::Describe(const FFFXValueShape& Shape, FFFXValueReader& Reader, int32 Indent)
{
    const FString Line = TEXT("\n") + FString::ChrN(Indent * 2, TEXT(' '));
    FString Text;
    if (Shape.Kind == EFFXValueKind::Struct)
    {
        for (const FFFXValueShape::FField& Field : Shape.Fields) Text += Line + Field.Name + TEXT(": ") + Describe(*Field.Shape, Reader, Indent + 1);
        return Text;
    }
    if (Shape.Kind == EFFXValueKind::List)
    {
        const int32 Count = Reader.Count();
        Text = FString::Printf(TEXT("%d"), Count);
        for (int32 Index = 0; Index < Count && Reader.IsWhole(); ++Index)
        {
            const FString Element = Describe(*Shape.Element, Reader, Indent + 1);
            if (Index < ShownElements) Text += Line + FString::Printf(TEXT("[%d] "), Index) + Element;
        }
        if (Count > ShownElements) Text += Line + FString::Printf(TEXT("and %d more"), Count - ShownElements);
        return Text;
    }
    return DescribeSimple(Shape.Kind, Reader);
}
