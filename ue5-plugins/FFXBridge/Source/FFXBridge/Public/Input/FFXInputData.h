#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Digital buttons FFX's input layer (fahrenheit/mods/ffx-ue5/src/Input/FfxInput.cs) knows how to
// press. Named for the original PS2-era DualShock layout (Select/Start), matching FfxButton on
// the mod side. Bit order in FFXInputState::ButtonMask must match FfxInputSyncModule's
// _buttonOrder table on the mod side - both sides just walk this list positionally, there's no
// separate wire-format enum to keep in sync.
enum class EFFXInputButton : uint8
{
    Square = 0,
    Cross,
    Circle,
    Triangle,
    L1,
    R1,
    L2,
    R2,
    Select,
    Start,
    L3,
    R3,
    DPadUp,
    DPadRight,
    DPadDown,
    DPadLeft,
};

// One frame of controller state to forward to FFX. Digital buttons only - no stick axes.
struct FFXInputState
{
    uint32 ButtonMask = 0;

    void SetButton(EFFXInputButton Button, bool bPressed)
    {
        const uint32 Bit = 1u << static_cast<uint8>(Button);
        if (bPressed)
            ButtonMask |= Bit;
        else
            ButtonMask &= ~Bit;
    }
};

// Writes FFXInputState into a named shared memory section that the FFX mod's
// FfxInputSyncModule reads every native frame and applies as an FFX pad source. This is the reverse
// direction of the geometry stream: UE5 is the writer here, FFX is the
// reader.
class FFXSharedInputWriter
{
public:
    bool Open();
    void Close();
    void Write(const FFXInputState& State);
    uint32 GetFrameCounter() const { return FrameCounter; }

private:
    FFXSharedMemoryChannel Channel;
    uint32 FrameCounter = 0;
};

constexpr TCHAR FFX_INPUT_MEMORY_NAME[] = TEXT("FFX_UE5_Input");
constexpr int32 FFX_INPUT_MEMORY_SIZE = 64;

namespace FFXInputOffsets
{
    constexpr int32 Frame      = 0;
    constexpr int32 ButtonMask = 4;
}
