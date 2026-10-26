using System;
using System.Runtime.InteropServices;
using Fahrenheit;

namespace FfxUe5;

/// <summary>Bot: Clears a DirectInput pad's D-pad while FFX is unfocused, where its failed read decodes as Up.</summary>
internal sealed unsafe class DirectInputPadFocusGuard
{
    // Bot: FUN_0062d550, thiscall; ends every device update.
    private const nint OFFSET_DEVICE_DISPATCH = 0x22D550;

    // Bot: The dispatcher is shared with keyboard/mouse, so writes are gated on the DirectInput pad vtable.
    private const nint OFFSET_DIRECTINPUT_PAD_VFTABLE = 0x73FF80;

    // Bot: DAT_00cc9ce8, the window DirectInput devices are acquired against.
    private const nint OFFSET_COOPERATIVE_WINDOW = 0x8C9CE8;

    private const int OffsetDPadUp   = 0x3A4;
    private const int DPadDirections = 4;

    [UnmanagedFunctionPointer(CallingConvention.ThisCall)]
    private delegate void d_DeviceDispatch(nint device);

    private static FhCallHandle<d_DeviceDispatch> Handle
        => new(new FhCallLocation("FFX.exe", OFFSET_DEVICE_DISPATCH));

    private readonly nint _directInputPadVftable = (nint)FhUtil.ptr_at<byte>(OFFSET_DIRECTINPUT_PAD_VFTABLE);
    private readonly nint* _cooperativeWindow    = (nint*)FhUtil.ptr_at<byte>(OFFSET_COOPERATIVE_WINDOW);

    public bool Install(FhModule owner) => Handle.hook(owner, h_device_dispatch);

    private void h_device_dispatch(nint device)
    {
        if (*(nint*)device == _directInputPadVftable && GetForegroundWindow() != *_cooperativeWindow)
            new Span<byte>((byte*)(device + OffsetDPadUp), DPadDirections).Clear();

        Handle.chain_from(h_device_dispatch).fnptr!(device);
    }

    [DllImport("user32.dll")]
    private static extern nint GetForegroundWindow();
}
