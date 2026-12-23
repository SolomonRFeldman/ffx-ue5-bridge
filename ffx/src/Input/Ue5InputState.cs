using System;

namespace FfxUe5;

/// <summary>Bot: The player's pad and keyboard at one moment, as UE5 sent them. The default is nothing pressed.</summary>
internal readonly record struct Ue5InputState(uint PadButtons, float LeftX, float LeftY, float RightX, float RightY, UInt128 Keys)
{
    public const int FirstKeyboardCode = 0x1C;
    public const int KeyboardCodeCount = 128;

    public bool IsDown(FfxButton button)
    {
        int bit = button - FfxButton.Square;
        return (uint)bit < 32 && (PadButtons & (1u << bit)) != 0;
    }

    public bool IsKeyDown(int keyboardCode)
    {
        int index = keyboardCode - FirstKeyboardCode;
        return (uint)index < KeyboardCodeCount && ((Keys >> index) & 1) != 0;
    }

    // Bot: axis as FFX's stick read numbers them: LX, LY, RX, RY.
    public float Stick(int axis) => axis switch
    {
        0 => LeftX,
        1 => LeftY,
        2 => RightX,
        3 => RightY,
        _ => 0f,
    };
}
