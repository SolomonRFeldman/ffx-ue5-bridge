using System;

namespace FfxUe5;

/// <summary>Bot: FFX's input manager (FFX.exe+0x8CB170), rebuilt every frame with or without a controller.</summary>
internal readonly unsafe struct FfxInputManager(nint address)
{
    private const int OffsetButtons      = 0x00;
    private const int OffsetBindingTable = 0xA4;

    // Bot: Pad slice of the {semantic, mask} binding table.
    private const int PadBindingsStart = 0x70;
    private const int PadBindingsEnd   = 0xE0;
    private const int BindingSize      = 8;

    private const float StickHalfRange = 127f;

    public uint Buttons
    {
        get => *(uint*)(address + OffsetButtons);
        set => *(uint*)(address + OffsetButtons) = value;
    }

    public uint MaskFor(FfxButton button)
    {
        nint table = *(nint*)(address + OffsetBindingTable);
        uint mask  = 0;
        for (int offset = PadBindingsStart; offset < PadBindingsEnd; offset += BindingSize)
        {
            if (*(int*)(table + offset) == (int)button)
                mask |= *(uint*)(table + offset + 4);
        }
        return mask;
    }

    public void SetAxis(FfxStickAxis axis, byte value)
        => *(float*)(address + (nint)axis) = Math.Clamp((value - FfxInput.AxisCenter) / StickHalfRange, -1f, 1f);
}
