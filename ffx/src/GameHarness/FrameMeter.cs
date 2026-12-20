using System;
using System.Diagnostics;
using System.Threading;

namespace FfxUe5;

// Bot: Measures a FrameRate over windows of a second or more from one call per frame. Count from one thread, read from any.
internal sealed class FrameMeter
{
    // Bot: Windows close about once a second, so one this old means frames stopped coming.
    private static readonly long StaleAfter = 2 * Stopwatch.Frequency;

    private sealed record Window(FrameRate Rate, long ClosedAt);

    private long _windowStart;
    private long _lastFrame;
    private int  _framesInWindow;
    private long _shortestInWindow = long.MaxValue;
    private long _longestInWindow;

    private Window _last = new(FrameRate.Stopped, 0);

    public FrameRate Current()
    {
        Window last = Volatile.Read(ref _last);
        return Stopwatch.GetTimestamp() - last.ClosedAt > StaleAfter ? FrameRate.Stopped : last.Rate;
    }

    public void Count()
    {
        long now = Stopwatch.GetTimestamp();
        if (_lastFrame == 0)
        {
            _lastFrame   = now;
            _windowStart = now;
            return;
        }

        long frame = now - _lastFrame;
        _shortestInWindow = Math.Min(_shortestInWindow, frame);
        _longestInWindow  = Math.Max(_longestInWindow, frame);
        _lastFrame = now;
        _framesInWindow++;

        long elapsed = now - _windowStart;
        if (elapsed < Stopwatch.Frequency) return;

        var rate = FrameRate.Of(_framesInWindow * (double)Stopwatch.Frequency / elapsed,
                                Milliseconds(_shortestInWindow), Milliseconds(_longestInWindow));
        Volatile.Write(ref _last, new Window(rate, now));
        _windowStart      = now;
        _framesInWindow   = 0;
        _shortestInWindow = long.MaxValue;
        _longestInWindow  = 0;
    }

    private static double Milliseconds(long timestamps) => timestamps * 1000.0 / Stopwatch.Frequency;
}
