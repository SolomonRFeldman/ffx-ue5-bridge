using System;
using System.Collections.Generic;
using System.Threading;

namespace FfxUe5;

/// <summary>
///     Digital buttons on FFX's shared Phyre::PFramework pad object (offsets are relative to
///     the pad object; see <see cref="FfxInputDriverModule"/> for how the object is reached).
///     Verified against the XInput decode in FUN_0062dd50: each value is the byte offset the
///     game writes a 0/1 press state into, cross-checked bit-for-bit against XINPUT_GAMEPAD's
///     wButtons layout. The DirectInput path (FUN_0062db80) copies its first 16 raw button
///     states into the same 0x398..0x3A7 range, then overwrites 0x3A4..0x3A7 with its POV-hat
///     decode - so this layout holds regardless of which device class populated it.
/// </summary>
public enum FfxButton : ushort
{
    Square = 0x398,
    Cross = 0x399,
    Circle = 0x39A,
    Triangle = 0x39B,
    L1 = 0x39C,
    R1 = 0x39D,
    L2 = 0x39E,
    R2 = 0x39F,
    Select = 0x3A0,
    Start = 0x3A1,
    L3 = 0x3A2,
    R3 = 0x3A3,
    DPadUp = 0x3A4,
    DPadRight = 0x3A5,
    DPadDown = 0x3A6,
    DPadLeft = 0x3A7,
}

/// <summary>
///     Analog stick axes on the same pad object. 0-255 range, a high Y value means "pushed down", 128 is neutral.
///     A high X value means "pushed right".
/// </summary>
public enum FfxStickAxis : ushort
{
    LeftX = 0x370,
    LeftY = 0x37C,
    RightX = 0x374,
    RightY = 0x380,
}

/// <summary>
///     Public API for driving FFX's controller input, one frame at a time. Backed by
///     <see cref="FfxInputDriverModule"/>, which applies and clears whatever was set here the
///     moment the game next polls its pad state - so <see cref="Press"/>/<see cref="SetAxis"/>
///     only affect the very next poll. Call them again every frame to hold something down;
///     simply not calling them is how you release. Safe to call from anywhere once the module
///     has initialized.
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

    internal static unsafe void Apply(nint padObject)
    {
        lock (_lock)
        {
            foreach ((FfxButton button, bool pressed) in _buttonsThisFrame)
                *(byte*)(padObject + (nint)button) = pressed ? (byte)1 : (byte)0;

            foreach ((FfxStickAxis axis, byte value) in _axesThisFrame)
                *(int*)(padObject + (nint)axis) = value;

            _buttonsThisFrame.Clear();
            _axesThisFrame.Clear();
        }
    }
}
