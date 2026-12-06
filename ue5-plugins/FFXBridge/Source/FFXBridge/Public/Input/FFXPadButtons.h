#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Input/FFXInputData.h"

struct FFXPadButtonKey
{
    FKey Key;
    EFFXInputButton Button;
};

// Bot: UE5's gamepad keys for FFX's pad buttons, and FFX's pad semantics (its bindings' pad codes) for them.
class FFXBRIDGE_API FFXPadButtons
{
public:
    static constexpr int32 FirstSemantic = 0x0B;

    static TConstArrayView<FFXPadButtonKey> All();

    // Bot: EKeys::Invalid for a semantic with no button.
    static FKey KeyOf(int32 Semantic);

    // Bot: INDEX_NONE for a key that isn't one of FFX's pad buttons.
    static int32 SemanticOf(const FKey& Key);
};
