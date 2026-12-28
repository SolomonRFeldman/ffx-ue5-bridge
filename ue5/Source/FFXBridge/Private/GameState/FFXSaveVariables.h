#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXStoryTypes.h"

// Bot: Reads FFX's save by offset. An offset outside it is an error, and reads as 0.
namespace FFXSaveVariables
{
    int32 Read(const TArray<uint8>& Save, int32 Offset, EFFXVariableType Type);
    float ReadFloat(const TArray<uint8>& Save, int32 Offset);
}
