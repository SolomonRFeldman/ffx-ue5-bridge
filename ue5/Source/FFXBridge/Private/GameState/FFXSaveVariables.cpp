#include "GameState/FFXSaveVariables.h"

namespace
{
    template <typename T>
    T ReadAt(const TArray<uint8>& Save, int32 Offset)
    {
        const bool bInside = Offset >= 0 && Offset <= Save.Num() - static_cast<int32>(sizeof(T));
        if (!ensureMsgf(bInside, TEXT("FFXBridge: asked for the save variable at 0x%X, but FFX's save is 0x%X bytes long."), Offset, Save.Num())) return T();

        T Value;
        FMemory::Memcpy(&Value, Save.GetData() + Offset, sizeof(T));
        return Value;
    }
}

int32 FFXSaveVariables::Read(const TArray<uint8>& Save, int32 Offset, EFFXVariableType Type)
{
    switch (Type)
    {
    case EFFXVariableType::UInt8:  return ReadAt<uint8>(Save, Offset);
    case EFFXVariableType::Int8:   return ReadAt<int8>(Save, Offset);
    case EFFXVariableType::UInt16: return ReadAt<uint16>(Save, Offset);
    case EFFXVariableType::Int16:  return ReadAt<int16>(Save, Offset);
    default:                       return ReadAt<int32>(Save, Offset);
    }
}

float FFXSaveVariables::ReadFloat(const TArray<uint8>& Save, int32 Offset)
{
    return ReadAt<float>(Save, Offset);
}
