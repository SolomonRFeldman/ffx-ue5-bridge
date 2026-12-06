#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"

struct FFXKeyboardCode
{
    FKey Key;
    int32 Code;
};

// Bot: FFX's keyboard codes, the keys its bindings name: Phyre keyboard semantics 0x1C..0x7B, which FFX's table
// DAT_00c30e90 maps to DirectInput scancodes. Numpad Enter (0x73) has no key of its own in UE5; Escape (0x40) is left
// out, since it opens FFX's own Esc menu, which UE5's pause menu replaces.
class FFXBRIDGE_API FFXKeyboardCodes
{
public:
    static constexpr int32 First = 0x1C;

    static TConstArrayView<FFXKeyboardCode> All();

    // Bot: EKeys::Invalid for a code with no key.
    static FKey KeyOf(int32 Code);

    // Bot: INDEX_NONE for a key FFX has no code for.
    static int32 CodeOf(const FKey& Key);
};
