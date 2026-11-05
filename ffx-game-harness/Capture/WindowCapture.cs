using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text;

namespace FfxGameHarness;

public sealed record CapturedImage(string Source, string Path, int Width, int Height, bool Blank);

// Bot: Grabs a window's client area as a PNG, even when it's covered, through PrintWindow's full-content mode.
internal static class WindowCapture
{
    private const uint PrintClientOnly        = 0x1;
    private const uint PrintRenderFullContent = 0x2;
    private const int  BlankSampleStride      = 97;

    // Bot: In the title of a play session's own window: UEditorEngine's "{Game} Preview [NetMode: {Mode}] ..." and FFXGameHarnessPlayCommand's.
    private const string PlayWindowTitleMark = " Preview [NetMode: ";

    private static readonly nint PerMonitorAwareV2 = -4;

    // Bot: A process's play session window when it has one, as an editor playing in a viewport hasn't, else its main window.
    public static nint WindowToCapture(Process process)
    {
        nint playWindow = 0;
        EnumWindows((window, _) =>
        {
            GetWindowThreadProcessId(window, out uint owner);
            if (owner != process.Id || !TitleOf(window).Contains(PlayWindowTitleMark)) return true;
            playWindow = window;
            return false;
        }, 0);
        return playWindow != 0 ? playWindow : process.MainWindowHandle;
    }

    private static string TitleOf(nint window)
    {
        var title = new StringBuilder(256);
        GetWindowText(window, title, title.Capacity);
        return title.ToString();
    }

    public static CapturedImage Save(string source, nint window, string path)
    {
        nint previousAwareness = SetThreadDpiAwarenessContext(PerMonitorAwareV2);
        try
        {
            if (!GetClientRect(window, out Rect client) || client.Width <= 0 || client.Height <= 0)
                throw new HarnessException($"{source}'s window has no client area to capture (minimised?)");

            using var bitmap = new Bitmap(client.Width, client.Height, PixelFormat.Format32bppArgb);
            using (Graphics graphics = Graphics.FromImage(bitmap))
            {
                nint dc = graphics.GetHdc();
                bool printed = PrintWindow(window, dc, PrintClientOnly | PrintRenderFullContent);
                graphics.ReleaseHdc(dc);
                if (!printed) throw new HarnessException($"PrintWindow failed for {source}'s window");
            }

            bitmap.Save(path, ImageFormat.Png);
            return new CapturedImage(source, path, client.Width, client.Height, IsBlank(bitmap));
        }
        finally
        {
            SetThreadDpiAwarenessContext(previousAwareness);
        }
    }

    // Bot: A window PrintWindow can't read comes back one flat colour, usually black.
    private static bool IsBlank(Bitmap bitmap)
    {
        Color first = bitmap.GetPixel(0, 0);
        int   total = bitmap.Width * bitmap.Height;
        for (int i = 0; i < total; i += BlankSampleStride)
        {
            if (bitmap.GetPixel(i % bitmap.Width, i / bitmap.Width) != first) return false;
        }
        return true;
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Rect
    {
        public int Left, Top, Right, Bottom;
        public readonly int Width  => Right - Left;
        public readonly int Height => Bottom - Top;
    }

    private delegate bool EnumWindowsCallback(nint window, nint parameter);

    [DllImport("user32.dll")]
    private static extern bool EnumWindows(EnumWindowsCallback callback, nint parameter);

    [DllImport("user32.dll")]
    private static extern uint GetWindowThreadProcessId(nint window, out uint processId);

    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetWindowText(nint window, StringBuilder text, int capacity);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool GetClientRect(nint window, out Rect rect);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool PrintWindow(nint window, nint dc, uint flags);

    [DllImport("user32.dll")]
    private static extern nint SetThreadDpiAwarenessContext(nint context);
}
