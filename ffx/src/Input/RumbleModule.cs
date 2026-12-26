using System.IO;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: Sends FFX's rumble to UE5, which owns the player's controller, and keeps FFX off its motors.</summary>
[FhLoad(FhGameId.FFX)]
public sealed class RumbleModule : FhModule
{
    // Bot: FUN_006329c0, thiscall on the input manager: runs pad n's small and large motor, 0 to 254 each, with every pad
    // read while the player's Vibration setting is on, attached pad or not.
    private const nint OffsetSetMotors = 0x2329C0;

    // Bot: FFX's thunk to XInputSetState. FFX calls it on each of its device updates, which would stop the rumble UE5
    // plays on an Xbox pad.
    private const nint OffsetXInputSetState = 0x5DA260;

    private const int   PlayerPad = 0;
    private const float FullSpeed = 255f;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_SetMotors(nint manager, int pad, uint small, uint large);

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate uint d_XInputSetState(uint user, nint vibration);

    private readonly CachedCall<d_SetMotors>      _setMotors      = CachedCall<d_SetMotors>.InFfx(OffsetSetMotors);
    private readonly CachedCall<d_XInputSetState> _xinputSetState = CachedCall<d_XInputSetState>.InFfx(OffsetXInputSetState);

    private readonly StateSender<Rumble> _rumble = Ue5Channels.SendState<Rumble>("ffx.rumble");
    private uint _count;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (!_setMotors.Hook(this, h_set_motors))
            _logger.Error("Couldn't hook FFX's rumble; controllers don't rumble.");
        if (!_xinputSetState.Hook(this, h_xinput_set_state))
            _logger.Error("Couldn't hook FFX's XInputSetState; FFX stops the rumble of Xbox controllers.");

        return true;
    }

    private void h_set_motors(nint manager, int pad, uint small, uint large)
    {
        if (pad == PlayerPad)
        {
            // Bot: As FFX itself, no rumble while the player is on the keyboard.
            bool onPad = new FfxInputManager(manager).PadUsedLast;
            _rumble.Set(new Rumble(onPad ? (byte)large / FullSpeed : 0f, onPad ? (byte)small / FullSpeed : 0f, ++_count));
        }

        _setMotors.Next(manager, pad, small, large);
    }

    private uint h_xinput_set_state(uint user, nint vibration) => 0;
}
