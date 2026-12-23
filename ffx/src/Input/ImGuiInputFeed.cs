using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;
using Hexa.NET.ImGui;

namespace FfxUe5;

// Bot: Gives Fahrenheit's ImGui windows (its save screen and settings) the player's devices as UE5 sends them, apart from
// FFX's bindings, as their own backend reads them beside FFX. That backend's keys need FFX's window focused, and its
// XInput would double a pad UE5 also forwards, so its pad events are dropped.
internal sealed unsafe class ImGuiInputFeed
{
    private static readonly (FfxButton Button, ImGuiKey Key)[] Bindings =
    [
        (FfxButton.Cross,     ImGuiKey.GamepadFaceDown),
        (FfxButton.Circle,    ImGuiKey.GamepadFaceRight),
        (FfxButton.Square,    ImGuiKey.GamepadFaceLeft),
        (FfxButton.Triangle,  ImGuiKey.GamepadFaceUp),
        (FfxButton.L1,        ImGuiKey.GamepadL1),
        (FfxButton.R1,        ImGuiKey.GamepadR1),
        (FfxButton.L2,        ImGuiKey.GamepadL2),
        (FfxButton.R2,        ImGuiKey.GamepadR2),
        (FfxButton.Select,    ImGuiKey.GamepadBack),
        (FfxButton.Start,     ImGuiKey.GamepadStart),
        (FfxButton.L3,        ImGuiKey.GamepadL3),
        (FfxButton.R3,        ImGuiKey.GamepadR3),
        (FfxButton.DPadUp,    ImGuiKey.GamepadDpadUp),
        (FfxButton.DPadRight, ImGuiKey.GamepadDpadRight),
        (FfxButton.DPadDown,  ImGuiKey.GamepadDpadDown),
        (FfxButton.DPadLeft,  ImGuiKey.GamepadDpadLeft),
    ];

    // Bot: FFX's stick axes, each with the ImGui keys of its negative and positive half; -1 Y is up.
    private static readonly (int Axis, ImGuiKey Negative, ImGuiKey Positive)[] Sticks =
    [
        (0, ImGuiKey.GamepadLStickLeft, ImGuiKey.GamepadLStickRight),
        (1, ImGuiKey.GamepadLStickUp,   ImGuiKey.GamepadLStickDown),
        (2, ImGuiKey.GamepadRStickLeft, ImGuiKey.GamepadRStickRight),
        (3, ImGuiKey.GamepadRStickUp,   ImGuiKey.GamepadRStickDown),
    ];

    // Bot: Where ImGui's own backend calls a stick pressed.
    private const float StickPressed = 0.1f;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_NewFrame();

    private readonly CachedCall<d_NewFrame> _newFrame = new(() => new FhCallHandle<d_NewFrame>(new FhCallLocation("cimgui.dll", "igNewFrame")));

    private readonly Ue5InputChannel _ue5 = new();

    private Ue5InputState _fed;
    private uint _driven;

    public bool Install(FhModule owner, FhLogger logger)
    {
        _ue5.Open(logger);
        return _newFrame.Hook(owner, h_new_frame);
    }

    // Bot: Game thread, at FFX's input commit: the buttons the pad sources (the harness) added to what the devices read.
    public void CaptureDriven(FfxInputManager manager, uint readFromDevices)
    {
        uint added  = manager.Buttons & ~readFromDevices;
        uint driven = 0;
        for (int i = 0; i < Bindings.Length; i++)
        {
            uint mask = manager.MaskFor(Bindings[i].Button);
            if (mask != 0 && (added & mask) == mask) driven |= 1u << i;
        }

        Volatile.Write(ref _driven, driven);
    }

    // Bot: Render thread. Runs after the Win32 backend's NewFrame, which queues the XInput pad's keys and drops
    // HasGamepad when none is attached, and before ImGui's, which processes the queue and zeroes every gamepad key
    // without HasGamepad.
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    private void h_new_frame()
    {
        DropQueuedGamepadEvents(ImGui.GetCurrentContext());
        Ue5InputState devices = _ue5.Read();
        ImGuiIOPtr io = ImGui.GetIO();
        FeedPad(io, devices);
        FeedKeyboard(io, devices);
        _fed = devices;
        _newFrame.Next();
    }

    private static void DropQueuedGamepadEvents(ImGuiContextPtr context)
    {
        ref ImVector<ImGuiInputEvent> queue = ref context.InputEventsQueue;
        ImGuiInputEvent* events = queue.Data;

        int kept = 0;
        for (int i = 0; i < queue.Size; i++)
        {
            if (events[i].Source != ImGuiInputSource.Gamepad) events[kept++] = events[i];
        }

        queue.Resize(kept);
    }

    // Bot: The whole pad every frame; ImGui ignores a key event that repeats its current state.
    private void FeedPad(ImGuiIOPtr io, in Ue5InputState devices)
    {
        io.BackendFlags |= ImGuiBackendFlags.HasGamepad;

        uint driven = Volatile.Read(ref _driven);
        for (int i = 0; i < Bindings.Length; i++)
            io.AddKeyEvent(Bindings[i].Key, devices.IsDown(Bindings[i].Button) || (driven & (1u << i)) != 0);

        foreach ((int axis, ImGuiKey negative, ImGuiKey positive) in Sticks)
        {
            float value = devices.Stick(axis);
            io.AddKeyAnalogEvent(negative, value < -StickPressed, MathF.Max(-value, 0f));
            io.AddKeyAnalogEvent(positive, value > StickPressed, MathF.Max(value, 0f));
        }
    }

    // Bot: Only changes, so a key held in FFX's own window isn't released by UE5 not holding it.
    private void FeedKeyboard(ImGuiIOPtr io, in Ue5InputState devices)
    {
        if (devices.Keys == _fed.Keys) return;

        foreach ((int code, ImGuiKey key) in ImGuiKeyboard.Keys)
        {
            bool isDown = devices.IsKeyDown(code);
            if (isDown != _fed.IsKeyDown(code)) io.AddKeyEvent(key, isDown);
        }

        io.AddKeyEvent(ImGuiKey.ModCtrl,  devices.IsKeyDown(ImGuiKeyboard.LeftCtrl)  || devices.IsKeyDown(ImGuiKeyboard.RightCtrl));
        io.AddKeyEvent(ImGuiKey.ModShift, devices.IsKeyDown(ImGuiKeyboard.LeftShift) || devices.IsKeyDown(ImGuiKeyboard.RightShift));
        io.AddKeyEvent(ImGuiKey.ModAlt,   devices.IsKeyDown(ImGuiKeyboard.LeftAlt)   || devices.IsKeyDown(ImGuiKeyboard.RightAlt));
    }
}
