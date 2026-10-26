using System;
using System.Collections.Generic;
using System.Threading;

namespace FfxUe5;

/// <summary>Bot: Phyre joypad button semantics.</summary>
public enum FfxButton
{
    Square = 0x0B,
    Cross = 0x0C,
    Circle = 0x0D,
    Triangle = 0x0E,
    L1 = 0x0F,
    R1 = 0x10,
    L2 = 0x11,
    R2 = 0x12,
    Select = 0x13,
    Start = 0x14,
    L3 = 0x15,
    R3 = 0x16,
    DPadUp = 0x17,
    DPadRight = 0x18,
    DPadDown = 0x19,
    DPadLeft = 0x1A,
}

/// <summary>Bot: Stick offsets on the input manager. Values are 0-255, 128 neutral, high Y is down.</summary>
public enum FfxStickAxis
{
    LeftX = 0x8C,
    LeftY = 0x90,
    RightX = 0x94,
    RightY = 0x98,
}

/// <summary>
///     Public API for driving FFX's controller input, one frame at a time. Backed by
///     <see cref="FfxInputDriverModule"/>, which applies and clears whatever was set here the
///     next time FFX's input manager commits a frame - so <see cref="Press"/>/<see cref="SetAxis"/>
///     only affect that one poll. Call them again every frame to hold something down; simply not
///     calling them is how you release. Works with or without a physical controller. Safe to call
///     from anywhere once the module has initialized.
/// </summary>
public static class FfxInput
{
    public const byte AxisMin = 0;
    public const byte AxisCenter = 128;
    public const byte AxisMax = 255;

    private static readonly Dictionary<FfxButton, bool> _buttonsThisFrame = new();
    private static readonly List<(FfxStickAxis axis, byte value)> _axesThisFrame = new();
    private static readonly Lock _lock = new();

    /// <summary>Marks <paramref name="button"/> as pressed for the next poll only.</summary>
    public static void Press(FfxButton button)
    {
        lock (_lock) _buttonsThisFrame[button] = true;
    }

    public static void ClearAllButtons()
    {
        lock (_lock)
        {
            foreach (FfxButton button in Enum.GetValues<FfxButton>())
                _buttonsThisFrame[button] = false;
        }
    }

    /// <summary>Sets <paramref name="axis"/> to <paramref name="value"/> for the next poll only.</summary>
    public static void SetAxis(FfxStickAxis axis, byte value)
    {
        lock (_lock) _axesThisFrame.Add((axis, value));
    }

    internal static void Apply(FfxInputManager manager)
    {
        lock (_lock)
        {
            ApplyThisFrame(manager);
            _buttonsThisFrame.Clear();
            _axesThisFrame.Clear();
        }
    }

    private static void ApplyThisFrame(FfxInputManager manager)
    {
        uint pressed  = 0;
        uint released = 0;
        foreach ((FfxButton button, bool isPressed) in _buttonsThisFrame)
        {
            if (isPressed) pressed  |= manager.MaskFor(button);
            else           released |= manager.MaskFor(button);
        }
        manager.Buttons = (manager.Buttons & ~released) | pressed;

        foreach ((FfxStickAxis axis, byte value) in _axesThisFrame)
            manager.SetAxis(axis, value);
    }
}
