#include "Channels/Format/FFXValueEncoder.h"

#include "Channels/Format/FFXValueBytes.h"
#include "Channels/Format/FFXValueShape.h"
#include "UObject/UnrealType.h"

namespace
{
    void EncodeProperty(const FProperty& Property, const void* Value, FFFXValueWriter& Writer)
    {
        if (const FBoolProperty* Bool = CastField<FBoolProperty>(&Property))
        {
            Writer.Number<uint8>(Bool->GetPropertyValue(Value) ? 1 : 0);
        }
        else if (Property.IsA<FStrProperty>())
        {
            Writer.Text(*static_cast<const FString*>(Value));
        }
        else if (const FStructProperty* Struct = CastField<FStructProperty>(&Property))
        {
            FFXValueEncoder::Encode(*Struct->Struct, Value, Writer);
        }
        else if (const FArrayProperty* Array = CastField<FArrayProperty>(&Property))
        {
            FScriptArrayHelper Elements(Array, Value);
            Writer.Number(Elements.Num());
            for (int32 Index = 0; Index < Elements.Num(); ++Index) EncodeProperty(*Array->Inner, Elements.GetRawPtr(Index), Writer);
        }
        else
        {
            Writer.Bytes.Append(static_cast<const uint8*>(Value), FFXValueKinds::SizeOf(*FFXValueKinds::SimpleKindOf(Property)));
        }
    }
}

void FFXValueEncoder::Encode(const UScriptStruct& Struct, const void* Value, FFFXValueWriter& Writer)
{
    for (TFieldIterator<FProperty> Property(&Struct); Property; ++Property)
    {
        EncodeProperty(**Property, Property->ContainerPtrToValuePtr<void>(Value), Writer);
    }
}
