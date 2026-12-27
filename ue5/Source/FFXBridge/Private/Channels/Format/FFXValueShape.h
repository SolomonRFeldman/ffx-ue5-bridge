#pragma once

#include "CoreMinimal.h"

class FFFXValueReader;
class FFFXValueWriter;
class FProperty;
class UScriptStruct;

// Bot: Matches the mod's ValueShape.cs, which describes the format.
enum class EFFXValueKind : uint8
{
    Bool = 1, Int8, UInt8, Int16, UInt16, Int32, UInt32, Int64, UInt64, Float, Double,
    Text,
    List,
    Struct,
};

// Bot: The shape of a value: a list has an Element, a struct its Fields in the order they are sent.
struct FFFXValueShape
{
    struct FField;

    EFFXValueKind Kind = EFFXValueKind::Struct;
    TSharedPtr<const FFFXValueShape> Element;
    TArray<FField> Fields;

    // Bot: Null, with OutError, when a property can't be sent.
    static TSharedPtr<const FFFXValueShape> Of(const UScriptStruct& Struct, FString& OutError);

    // Bot: Null when the bytes aren't a shape.
    static TSharedPtr<const FFFXValueShape> Read(FFFXValueReader& Reader);
    void Write(FFFXValueWriter& Writer) const;

    // Bot: The bytes a value takes, or 0 when that varies with the value.
    int32 FixedSize() const;
    FString Describe() const;
};

struct FFFXValueShape::FField
{
    FString Name;
    TSharedPtr<const FFFXValueShape> Shape;
};

namespace FFXValueKinds
{
    // Bot: 0 for the kinds that aren't one number.
    int32 SizeOf(EFFXValueKind Kind);

    // Bot: Whether every value of a kind fits another. A double may round to a float, as Unreal's positions are doubles.
    bool Fits(EFFXValueKind Sent, EFFXValueKind Wanted);

    bool IsInteger(EFFXValueKind Kind);

    bool IsEnum(const FProperty& Property);

    // Bot: Unset for a property that isn't a number, a bool, an enum or text.
    TOptional<EFFXValueKind> SimpleKindOf(const FProperty& Property);

    // Bot: Without case, and an Unreal bool may start with a b the sender leaves out.
    bool IsNamed(const FProperty& Property, const FFFXValueShape::FField& Field);
}
