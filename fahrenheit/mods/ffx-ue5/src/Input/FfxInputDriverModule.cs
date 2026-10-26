using System;
using System.IO;
using System.Runtime.InteropServices;
using Fahrenheit;
using Fahrenheit.Events;

namespace FfxUe5;

/// <summary>
///     Drives FFX's controller input by hooking the shared Phyre::PFramework pad dispatcher
///     (FUN_0062d700, called at the end of both PInputDevicePadDirectInput and
///     PInputDevicePadXInput's per-frame updates) and applying whatever <see cref="FfxInput"/>
///     currently has pressed/set, right before the real dispatch reads it.
///     <para/>
///     This has to patch here rather than after either device class's update call returns:
///     the dispatcher reads and broadcasts axis values to registered listeners synchronously,
///     inside that same call, so a post-hoc patch would always be one frame late. Digital
///     button reads elsewhere in the game tolerate a post-hoc patch, but axes don't - patching
///     here works for both uniformly.
///     <para/>
///     FUN_0062d700 is a shared utility, also called by at least one other, differently-shaped
///     device class (likely keyboard/mouse) - patching unconditionally corrupts those objects.
///     Every write is gated on the object's vtable pointer (offset 0) matching one of the two
///     known pad-class vtables.
/// </summary>
[FhLoad(FhGameId.FFX | FhGameId.FFX2)]
public sealed unsafe class FfxInputDriverModule : FhModule
{
    // FFX.exe+0x22D550 (__thiscall void(this) - verified via disassembly: this arrives in ECX,
    // plain RET with no stack args).
    private const nint OFFSET_PAD_DISPATCH = 0x22D550;

    // Ghidra-static addresses of Phyre::PFramework::PInputDevicePadDirectInput::vftable and
    // ...PInputDevicePadXInput::vftable (found as literal immediates in FUN_006242a0's
    // disassembly), converted to RVA (static - 0x400000) and resolved to the runtime,
    // relocation-safe address via FhUtil.ptr_at (FhEnvironment.BaseAddr itself is internal to
    // Fahrenheit's own assembly, so it isn't directly usable from a mod).
    private static readonly nint _vftableDirectInputPad = (nint)FhUtil.ptr_at<byte>(0x73FF80);
    private static readonly nint _vftableXInputPad = (nint)FhUtil.ptr_at<byte>(0x73FF9C);

    // Bot: The HWND every Phyre DirectInput device was given in SetCooperativeLevel (DAT_00cc9ce8).
    private static readonly nint* _cooperativeWindow = (nint*)FhUtil.ptr_at<byte>(0x8C9CE8);

    private const int OffsetDPadUp   = 0x3A4;
    private const int DPadDirections = 4;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_PadDispatch(nint this_);

    public override bool init(FhModContext mod_context, FileStream global_state_file)
    {
        if (FhGlobal.game_id != FhGameId.FFX)
        {
            _logger.Warning("Pad dispatch offset not yet mapped for this game; input driving disabled.");
            return true;
        }

        var handle = new FhCallHandle<d_PadDispatch>(new FhCallLocation("FFX.exe", OFFSET_PAD_DISPATCH));
        if (!handle.hook(this, h_pad_dispatch))
            _logger.Warning("Failed to hook pad dispatch; input driving disabled.");

        return true;
    }

    private void h_pad_dispatch(nint this_)
    {
        nint vftable = *(nint*)this_;
        if (vftable == _vftableDirectInputPad && GetForegroundWindow() != *_cooperativeWindow)
            ClearDPad(this_);

        if (vftable == _vftableDirectInputPad || vftable == _vftableXInputPad)
            FfxInput.Apply(this_);

        var handle = new FhCallHandle<d_PadDispatch>(new FhCallLocation("FFX.exe", OFFSET_PAD_DISPATCH));
        handle.chain_from(h_pad_dispatch).fnptr!(this_);
    }

    // Bot: Phyre's DirectInput pads are foreground-only, so their read fails while FFX is in the background, and
    // FUN_0062d9d0 decodes the zeroed DIJOYSTATE2 anyway: POV 0 means 0 degrees, a held D-pad Up.
    private static void ClearDPad(nint padObject)
        => new Span<byte>((byte*)(padObject + OffsetDPadUp), DPadDirections).Clear();

    [DllImport("user32.dll")]
    private static extern nint GetForegroundWindow();
}
