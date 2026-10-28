using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

namespace FfxGameHarness;

public sealed record CapturedImage(string Source, string Path, int Width, int Height, bool Blank);

// Bot: Grabs a window's client area as a PNG, even when it's covered, through PrintWindow's full-content mode.
internal static class WindowCapture
{
    private const uint PrintClientOnly        = 0x1;
    private const uint PrintRenderFullContent = 0x2;
    private const int  BlankSampleStride      = 97;

    private static readonly nint PerMonitorAwareV2 = -4;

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

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool GetClientRect(nint window, out Rect rect);

    [DllImport("user32.dll", SetLastError = true)]
    private static extern bool PrintWindow(nint window, nint dc, uint flags);

    [DllImport("user32.dll")]
    private static extern nint SetThreadDpiAwarenessContext(nint context);
}
