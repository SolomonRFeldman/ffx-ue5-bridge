using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;

using Fahrenheit;

namespace FfxUe5;

// Bot: Keeps FFX's window from ever being shown. FFX creates it hidden and shows it once set up, so its ShowWindow and
// SetWindowPos calls on that window are refused until it is revealed.
internal sealed unsafe class HiddenGameWindow
{
    private const string FfxWindowClass = "PhyreFrameworkClass";
    private const int    SwHide         = 0;
    private const int    SwShow         = 5;
    private const uint   SwpShowWindow  = 0x40;

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate BOOL d_ShowWindow(HWND window, int command);

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    private delegate BOOL d_SetWindowPos(HWND window, HWND insertAfter, int x, int y, int width, int height, uint flags);

    private static FhCallHandle<d_ShowWindow> ShowWindow => new(new FhCallLocation("user32.dll", "ShowWindow"));
    private static FhCallHandle<d_SetWindowPos> SetWindowPos => new(new FhCallLocation("user32.dll", "SetWindowPos"));

    private HWND _ffxWindow;
    private int  _refusedShowCommand = SwShow;
    private volatile bool _revealed;

    public bool Install(FhModule owner) => ShowWindow.hook(owner, h_show_window) && SetWindowPos.hook(owner, h_set_window_pos);

    // Bot: Async, as FFX's window belongs to its main thread, which may be waiting on the caller.
    public void Reveal()
    {
        _revealed = true;
        if (!_ffxWindow.IsNull) ShowWindowAsync(_ffxWindow, _refusedShowCommand);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private BOOL h_show_window(HWND window, int command)
    {
        if (!_revealed && command != SwHide && IsFfxWindow(window))
        {
            _refusedShowCommand = command;
            return false;
        }

        return ShowWindow.chain_from(h_show_window).fnptr!(window, command);
    }

    [UnmanagedCallConv(CallConvs = [typeof(CallConvStdcall)])]
    private BOOL h_set_window_pos(HWND window, HWND insertAfter, int x, int y, int width, int height, uint flags)
    {
        if (!_revealed && IsFfxWindow(window)) flags &= ~SwpShowWindow;

        return SetWindowPos.chain_from(h_set_window_pos).fnptr!(window, insertAfter, x, y, width, height, flags);
    }

    private bool IsFfxWindow(HWND window)
    {
        if (window == _ffxWindow) return true;
        if (!_ffxWindow.IsNull || window.IsNull) return false;

        char* name = stackalloc char[32];
        int length = GetClassNameW(window, name, 32);
        if (!new string(name, 0, length).Equals(FfxWindowClass)) return false;

        _ffxWindow = window;
        return true;
    }

    [DllImport("user32.dll")]
    private static extern int GetClassNameW(HWND window, char* name, int capacity);

    [DllImport("user32.dll")]
    private static extern BOOL ShowWindowAsync(HWND window, int command);
}
