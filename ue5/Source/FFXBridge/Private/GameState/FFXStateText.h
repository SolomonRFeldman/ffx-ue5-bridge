#pragma once

#include "CoreMinimal.h"

namespace FFXStateText
{
    // Bot: A struct's fields and their values, as Unreal writes them.
    template <typename T>
    FString Of(const T& Value)
    {
        FString Text;
        T::StaticStruct()->ExportText(Text, &Value, nullptr, nullptr, PPF_None, nullptr);
        return Text;
    }
}
