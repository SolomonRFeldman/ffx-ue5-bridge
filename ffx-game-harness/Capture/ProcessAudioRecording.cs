using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

namespace FfxGameHarness;

// Bot: One process tree's own sound, as Windows mixes it for that process alone, written as an AudioTrack's PCM until
// Stop. Nothing else on the PC is in it, and it doesn't depend on the speakers' volume. Packets keep their place in
// time: a stretch the process sent nothing for is written as silence.
internal sealed class ProcessAudioRecording : IDisposable
{
    private const double GapToleranceSeconds = 0.01;

    private static readonly TimeSpan PollInterval = TimeSpan.FromMilliseconds(10);

    private readonly string              _path;
    private readonly long                _clockStartTimestamp;
    private readonly IAudioClient        _client;
    private readonly IAudioCaptureClient _capture;
    private readonly FileStream          _file;
    private readonly Thread              _thread;

    private volatile bool _stopping;
    private long          _framesWritten;
    private long?         _firstPacketTimestamp;
    private int           _peak;
    private Exception?    _failure;

    private ProcessAudioRecording(string path, Stopwatch clock, ProcessLoopback.Stream stream)
    {
        _path                = path;
        _clockStartTimestamp = Stopwatch.GetTimestamp() - clock.ElapsedTicks;
        _client              = stream.Client;
        _capture             = stream.Capture;
        _file                = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.Read);
        _thread              = new Thread(Run) { IsBackground = true, Name = "process audio recording", Priority = ThreadPriority.AboveNormal };
    }

    public static ProcessAudioRecording Start(int processId, string path, Stopwatch clock)
    {
        var recording = new ProcessAudioRecording(path, clock, ProcessLoopback.Open(processId));
        Marshal.ThrowExceptionForHR(recording._client.Start());
        recording._thread.Start();
        return recording;
    }

    public string Path => _path;

    // Bot: Where the first sample falls on the recording's clock, from Windows's own timestamp of the first packet; null
    // until one came.
    public double? StartSeconds => _firstPacketTimestamp is { } first ? (double)(first - _clockStartTimestamp) / Stopwatch.Frequency : null;

    // Bot: The loudest sample in dBFS, null for all silence.
    public double? PeakDbfs => _peak == 0 ? null : Math.Round(20 * Math.Log10(_peak / 32768.0), 1);

    public string? Failure => _failure?.Message;

    public void Stop()
    {
        if (_stopping) return;
        _stopping = true;
        _thread.Join();
        _client.Stop();
        _file.Dispose();
    }

    private void Run()
    {
        try
        {
            while (!_stopping)
            {
                Drain();
                Thread.Sleep(PollInterval);
            }
            Drain();
        }
        catch (Exception e)
        {
            _failure = e;
        }
    }

    private void Drain()
    {
        while (true)
        {
            Marshal.ThrowExceptionForHR(_capture.GetNextPacketSize(out uint packetFrames));
            if (packetFrames == 0) return;

            Marshal.ThrowExceptionForHR(_capture.GetBuffer(out IntPtr data, out uint frames, out uint flags, out _, out ulong qpcPosition));
            try
            {
                long packetTimestamp = ProcessLoopback.ToStopwatchTimestamp(qpcPosition);
                _firstPacketTimestamp ??= packetTimestamp;
                PadSilenceUntil(packetTimestamp);
                if ((flags & ProcessLoopback.SilentBufferFlag) != 0) WriteSilence(frames);
                else Write(data, (int)frames);
            }
            finally
            {
                _capture.ReleaseBuffer(frames);
            }
        }
    }

    private void PadSilenceUntil(long packetTimestamp)
    {
        double packetSeconds = (double)(packetTimestamp - _firstPacketTimestamp!.Value) / Stopwatch.Frequency;
        long   missing       = (long)(packetSeconds * AudioTrack.SampleRate) - _framesWritten;
        if (missing > GapToleranceSeconds * AudioTrack.SampleRate) WriteSilence(missing);
    }

    private void Write(IntPtr data, int frames)
    {
        var bytes = new byte[frames * AudioTrack.BytesPerFrame];
        Marshal.Copy(data, bytes, 0, bytes.Length);
        for (int i = 0; i < bytes.Length; i += 2)
            _peak = Math.Max(_peak, Math.Abs((int)BitConverter.ToInt16(bytes, i)));
        _file.Write(bytes);
        _framesWritten += frames;
    }

    private void WriteSilence(long frames)
    {
        _file.Write(new byte[frames * AudioTrack.BytesPerFrame]);
        _framesWritten += frames;
    }

    public void Dispose()
    {
        Stop();
        Marshal.ReleaseComObject(_capture);
        Marshal.ReleaseComObject(_client);
    }
}
