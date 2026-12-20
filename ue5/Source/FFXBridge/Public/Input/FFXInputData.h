#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: FFX's pad buttons, in the order of its Phyre pad semantics (0x0B Square .. 0x1A DPadLeft): bit i of
// FFXInputState::PadButtons is semantic 0x0B + i. The mod's FfxButton enum names the same semantics.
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

// Bot: FFX's stick axes, in the order its stick read takes them. Each is -1..1; -1 Y is up.
enum class EFFXStickAxis : uint8
{
    LeftX = 0,
    LeftY,
    RightX,
    RightY,
    Count,
};

// Bot: One frame of the player's devices as FFX sees them: its pad and its keyboard. FFX's own bindings turn them into
// game buttons.
struct FFXInputState
{
    static constexpr int32 KeyboardWords = 4;

    uint32 PadButtons = 0;
    float Sticks[static_cast<int32>(EFFXStickAxis::Count)] = {};
    // Bot: Bit i is FFX keyboard code FFXKeyboardCodes::First + i.
    uint32 KeyboardKeys[KeyboardWords] = {};

    void PressButton(EFFXInputButton Button)
    {
        PadButtons |= 1u << static_cast<uint8>(Button);
    }

    void SetStick(EFFXStickAxis Axis, float Value)
    {
        Sticks[static_cast<int32>(Axis)] = Value;
    }

    void PressKey(int32 KeyIndex)
    {
        KeyboardKeys[KeyIndex / 32] |= 1u << (KeyIndex % 32);
    }
};

// Bot: Writes FFXInputState into a named shared memory section that the FFX mod's Ue5InputDevicesModule answers FFX's
// device reads from: UE5 writes, FFX reads.
class FFXSharedInputWriter
{
public:
    bool Open();
    void Close();
    void Write(const FFXInputState& State);

private:
    FFXSharedMemoryChannel Channel;
    uint32 FrameCounter = 0;
};

constexpr TCHAR FFX_INPUT_MEMORY_NAME[] = TEXT("FFX_UE5_Input");
constexpr int32 FFX_INPUT_MEMORY_SIZE = 64;

namespace FFXInputOffsets
{
    constexpr int32 Frame        = 0;
    constexpr int32 PadButtons   = 4;
    constexpr int32 Sticks       = 8;
    constexpr int32 KeyboardKeys = 24;
}
