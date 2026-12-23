using System.IO;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

/// <summary>
///     Bot: Makes UE5 FFX's only pad and keyboard: FFX's device reads answer from what UE5 sent, never from its own
///     devices, so its bindings, rebinding and menus all run on what the player pressed in UE5. That is taken in at FFX's
///     device update, so whatever holds the update back, as Fahrenheit does behind its own windows, holds UE5's input back
///     too.
/// </summary>
[FhLoad(FhGameId.FFX)]
public sealed class Ue5InputDevicesModule : FhModule
{
    // Bot: FUN_0062e340, WinMain's one call per frame: PInput::Update (FUN_00625770), then PApplication's tick.
    private const nint OffsetFrameStep    = 0x22E340;
    private const nint OffsetDeviceUpdate = 0x225770;

    // Bot: FUN_00629d50 and FUN_00629ca0, thiscall on the input system (FUN_00623b90): "is keyboard code / pad semantic
    // held on device n". Every keyboard and pad button read in FFX goes through one of them.
    private const nint OffsetIsKeyDown    = 0x229D50;
    private const nint OffsetIsButtonDown = 0x229CA0;

    // Bot: FUN_00628470, thiscall on the input system's device table: pad n's stick axis (0 LX, 1 LY, 2 RX, 3 RY), -1..1.
    // FUN_00628460, which every stick read calls, jumps to it.
    private const nint OffsetStick = 0x228470;

    private const uint PlayerDevice = 0;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_Step();

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate byte d_IsDown(nint inputSystem, int code, uint device);

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate float d_Stick(nint deviceTable, int axis, uint device);

    private readonly CachedCall<d_Step>   _frameStep    = CachedCall<d_Step>.InFfx(OffsetFrameStep);
    private readonly CachedCall<d_Step>   _deviceUpdate = CachedCall<d_Step>.InFfx(OffsetDeviceUpdate);
    private readonly CachedCall<d_IsDown> _isKeyDown    = CachedCall<d_IsDown>.InFfx(OffsetIsKeyDown);
    private readonly CachedCall<d_IsDown> _isButtonDown = CachedCall<d_IsDown>.InFfx(OffsetIsButtonDown);
    private readonly CachedCall<d_Stick>  _stick        = CachedCall<d_Stick>.InFfx(OffsetStick);

    private readonly Ue5InputChannel _ue5 = new();

    private Ue5InputState _devices;

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        _ue5.Open(_logger);

        if (!_isKeyDown.Hook(this, h_is_key_down) || !_isButtonDown.Hook(this, h_is_button_down) || !_stick.Hook(this, h_stick))
            _logger.Error("Couldn't hook FFX's device reads; FFX reads its own devices, not UE5's input.");

        if (!_frameStep.Hook(this, h_frame_step) || !_deviceUpdate.Hook(this, h_device_update))
            _logger.Error("Couldn't hook FFX's device update; FFX gets no input from UE5.");

        return true;
    }

    // Bot: A frame whose device update is held back has nothing pressed, rather than the last frame's keys stuck down.
    private int h_frame_step()
    {
        _devices = default;
        return _frameStep.Next();
    }

    private int h_device_update()
    {
        _devices = _ue5.Read();
        return _deviceUpdate.Next();
    }

    private byte h_is_key_down(nint inputSystem, int code, uint device)
        => device == PlayerDevice && _devices.IsKeyDown(code) ? (byte)1 : (byte)0;

    private byte h_is_button_down(nint inputSystem, int semantic, uint device)
        => device == PlayerDevice && _devices.IsDown((FfxButton)semantic) ? (byte)1 : (byte)0;

    private float h_stick(nint deviceTable, int axis, uint device)
        => device == PlayerDevice ? _devices.Stick(axis) : 0f;
}
