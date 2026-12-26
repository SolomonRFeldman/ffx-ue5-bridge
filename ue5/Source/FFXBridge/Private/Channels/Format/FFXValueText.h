#pragma once

#include "CoreMinimal.h"

class FFFXValueReader;
struct FFFXValueShape;

namespace FFXValueText
{
    // Bot: A value as text, a field or element a line.
    FString Describe(const FFFXValueShape& Shape, FFFXValueReader& Reader, int32 Indent = 0);
}
