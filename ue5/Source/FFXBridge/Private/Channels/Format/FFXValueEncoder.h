#pragma once

#include "CoreMinimal.h"

class FFFXValueWriter;
class UScriptStruct;

namespace FFXValueEncoder
{
    // Bot: Packs a struct by the shape FFFXValueShape::Of gives it.
    void Encode(const UScriptStruct& Struct, const void* Value, FFFXValueWriter& Writer);
}
