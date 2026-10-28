using System;

namespace FfxUe5;

/// <summary>Bot: FFX's input manager (FFX.exe+0x8CB170), rebuilt every frame with or without a controller.</summary>
public readonly unsafe struct FfxInputManager
{
    private const int OffsetButtons      = 0x00;
    private const int OffsetBindingTable = 0xA4;

    // Bot: Pad slice of the {semantic, mask} binding table.
    private const int PadBindingsStart = 0x70;
    private const int PadBindingsEnd   = 0xE0;
    private const int BindingSize      = 8;

    private readonly nint _address;

    internal FfxInputManager(nint address) => _address = address;

    public uint Buttons
    {
        get => *(uint*)(_address + OffsetButtons);
        set => *(uint*)(_address + OffsetButtons) = value;
    }

    public uint MaskFor(FfxButton button)
    {
        nint table = *(nint*)(_address + OffsetBindingTable);
        uint mask  = 0;
        for (int offset = PadBindingsStart; offset < PadBindingsEnd; offset += BindingSize)
        {
            if (*(int*)(table + offset) == (int)button)
                mask |= *(uint*)(table + offset + 4);
        }
        return mask;
    }

    public void Press(FfxButton button) => Buttons |= MaskFor(button);

    public void Release(FfxButton button) => Buttons &= ~MaskFor(button);

    public void SetAxis(FfxStickAxis axis, float value) => *(float*)(_address + (nint)axis) = value;
}
