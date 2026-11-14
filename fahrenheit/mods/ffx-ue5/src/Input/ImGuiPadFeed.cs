using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Threading;

using Fahrenheit;
using Hexa.NET.ImGui;

namespace FfxUe5;

// Bot: Makes FFX's committed pad the only gamepad Fahrenheit's ImGui windows (its save screen) see. Their backend
// reads XInput itself, which never sees the buttons UE5 or the harness write, and would double a real pad UE5 also
// forwards.
internal sealed unsafe class ImGuiPadFeed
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

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_NewFrame();

    private static FhCallHandle<d_NewFrame> NewFrame => new(new FhCallLocation("cimgui.dll", "igNewFrame"));

    private uint _committed;

    // Bot: Looked up once; see RenderingHooksModule.
    private d_NewFrame? _newFrameNext;

    // Bot: Fahrenheit creates its ImGui context at platform bind, before PlatformBound is raised.
    public static bool ImGuiRunning => !ImGui.GetCurrentContext().IsNull;

    public bool Install(FhModule owner) => NewFrame.hook(owner, h_new_frame);

    // Bot: Game thread, at FFX's input commit, after every pad source applied.
    public void Capture(FfxInputManager manager)
    {
        uint pressed = 0;
        for (int i = 0; i < Bindings.Length; i++)
        {
            uint mask = manager.MaskFor(Bindings[i].Button);
            if (mask != 0 && (manager.Buttons & mask) == mask) pressed |= 1u << i;
        }

        Volatile.Write(ref _committed, pressed);
    }

    // Bot: Render thread. Runs after the Win32 backend's NewFrame, which queues the XInput pad's keys and drops
    // HasGamepad when none is attached, and before ImGui's, which processes the queue and zeroes every gamepad key
    // without HasGamepad.
    [UnmanagedCallConv(CallConvs = [typeof(CallConvCdecl)])]
    private void h_new_frame()
    {
        DropQueuedGamepadEvents(ImGui.GetCurrentContext());
        Feed(ImGui.GetIO());
        (_newFrameNext ??= NewFrame.chain_from(h_new_frame).fnptr!)();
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
    private void Feed(ImGuiIOPtr io)
    {
        io.BackendFlags |= ImGuiBackendFlags.HasGamepad;

        uint pressed = Volatile.Read(ref _committed);
        for (int i = 0; i < Bindings.Length; i++)
            io.AddKeyEvent(Bindings[i].Key, (pressed & (1u << i)) != 0);
    }
}
