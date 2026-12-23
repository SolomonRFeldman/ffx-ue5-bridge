using System;

namespace FfxUe5;

/// <summary>Bot: FFX's input manager (FFX.exe+0x8CB170), rebuilt every frame with or without a controller.</summary>
public readonly unsafe struct FfxInputManager
{
    private const int OffsetButtons      = 0x00;
    private const int OffsetBindingTable = 0xA4;
    private const int OffsetPadUsedLast  = 0xA8;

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

    // Bot: Whether the player last pressed the pad rather than the keyboard.
    public bool PadUsedLast => *(int*)(_address + OffsetPadUsedLast) != 0;

    // Bot: The actions button triggers under FFX's default pad layout, whatever the player rebound it to: the table's
    // entry k is binding slot k (FUN_006315c0).
    public uint MaskFor(FfxButton button)
    {
        nint table = *(nint*)(_address + OffsetBindingTable);
        uint mask  = 0;
        for (int offset = PadBindingsStart; offset < PadBindingsEnd; offset += BindingSize)
        {
            if (FfxKeyBindings.Default(offset / BindingSize) == (int)button)
                mask |= *(uint*)(table + offset + 4);
        }
        return mask;
    }

    public void Press(FfxButton button) => Buttons |= MaskFor(button);

    public void Release(FfxButton button) => Buttons &= ~MaskFor(button);

    public void SetAxis(FfxStickAxis axis, float value) => *(float*)(_address + (nint)axis) = value;
}
