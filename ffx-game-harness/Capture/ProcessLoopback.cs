using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Threading.Tasks;

namespace FfxGameHarness;

// Bot: WASAPI process loopback (Windows 10 2004+): an audio stream of one process tree's mix rather than a device's,
// converted by Windows to AudioTrack's format.
internal static class ProcessLoopback
{
    private const string VirtualDevice            = "VAD\\Process_Loopback";
    private const int    ActivationTypeProcess    = 1;
    private const int    IncludeTargetProcessTree = 0;
    private const ushort VtBlob                   = 65;
    private const int    SharedMode               = 0;
    private const long   BufferHns                = 10_000_000;
    private const long   HnsPerSecond             = 10_000_000;

    private const uint Loopback          = 0x00020000;
    private const uint AutoConvertPcm    = 0x80000000;
    private const uint SrcDefaultQuality = 0x08000000;
    private const uint StreamFlags       = Loopback | AutoConvertPcm | SrcDefaultQuality;

    public const uint SilentBufferFlag = 0x2;

    private static readonly TimeSpan ActivateLimit = TimeSpan.FromSeconds(5);

    public sealed record Stream(IAudioClient Client, IAudioCaptureClient Capture);

    // Bot: Initialized but not started.
    public static Stream Open(int processId)
    {
        IAudioClient client = Activate(processId);
        var format = new WaveFormatEx(AudioTrack.SampleRate, AudioTrack.Channels, AudioTrack.BitsPerSample);
        Marshal.ThrowExceptionForHR(client.Initialize(SharedMode, StreamFlags, BufferHns, 0, ref format, IntPtr.Zero));
        Guid captureId = typeof(IAudioCaptureClient).GUID;
        Marshal.ThrowExceptionForHR(client.GetService(ref captureId, out object capture));
        return new Stream(client, (IAudioCaptureClient)capture);
    }

    // Bot: Packet times come as QPC in 100 ns units.
    public static long ToStopwatchTimestamp(ulong qpcPosition) => (long)((double)qpcPosition * Stopwatch.Frequency / HnsPerSecond);

    private static IAudioClient Activate(int processId)
    {
        int    paramsSize = Marshal.SizeOf<ActivationParams>();
        IntPtr parameters = Marshal.AllocHGlobal(paramsSize);
        IntPtr variant    = Marshal.AllocHGlobal(Marshal.SizeOf<BlobVariant>());
        try
        {
            Marshal.StructureToPtr(new ActivationParams { ActivationType = ActivationTypeProcess, TargetProcessId = (uint)processId, LoopbackMode = IncludeTargetProcessTree },
                                   parameters, false);
            Marshal.StructureToPtr(new BlobVariant { Vt = VtBlob, Size = (uint)paramsSize, Data = parameters }, variant, false);

            var handler = new ActivationHandler();
            Marshal.ThrowExceptionForHR(ActivateAudioInterfaceAsync(VirtualDevice, typeof(IAudioClient).GUID, variant, handler, out _));
            if (!handler.Done.Wait(ActivateLimit))
                throw new HarnessException($"Windows didn't open process {processId}'s sound within {ActivateLimit.TotalSeconds:0}s");
            return handler.Done.Result;
        }
        finally
        {
            Marshal.FreeHGlobal(variant);
            Marshal.FreeHGlobal(parameters);
        }
    }

    [DllImport("Mmdevapi.dll", ExactSpelling = true)]
    private static extern int ActivateAudioInterfaceAsync([MarshalAs(UnmanagedType.LPWStr)] string deviceInterfacePath,
                                                          [MarshalAs(UnmanagedType.LPStruct)] Guid riid, IntPtr activationParams,
                                                          IActivateAudioInterfaceCompletionHandler completionHandler,
                                                          out IActivateAudioInterfaceAsyncOperation operation);

    [StructLayout(LayoutKind.Sequential)]
    private struct ActivationParams
    {
        public int  ActivationType;
        public uint TargetProcessId;
        public int  LoopbackMode;
    }

    // Bot: A PROPVARIANT holding a BLOB, as laid out on x64.
    [StructLayout(LayoutKind.Explicit)]
    private struct BlobVariant
    {
        [FieldOffset(0)]  public ushort Vt;
        [FieldOffset(8)]  public uint   Size;
        [FieldOffset(16)] public IntPtr Data;
    }

    // Bot: Windows calls back on its own thread and refuses a handler that isn't agile.
    [ComVisible(true), ClassInterface(ClassInterfaceType.None)]
    private sealed class ActivationHandler : IActivateAudioInterfaceCompletionHandler, IAgileObject
    {
        private readonly TaskCompletionSource<IAudioClient> _done = new(TaskCreationOptions.RunContinuationsAsynchronously);

        public Task<IAudioClient> Done => _done.Task;

        public int ActivateCompleted(IActivateAudioInterfaceAsyncOperation operation)
        {
            int hr = operation.GetActivateResult(out int activateResult, out object client);
            if (hr < 0 || activateResult < 0)
                _done.TrySetException(new HarnessException($"Windows refused process loopback (0x{(hr < 0 ? hr : activateResult):X8})"));
            else
                _done.TrySetResult((IAudioClient)client);
            return 0;
        }
    }
}

[StructLayout(LayoutKind.Sequential, Pack = 2)]
internal struct WaveFormatEx(int sampleRate, int channels, int bits)
{
    public ushort FormatTag      = 1;
    public ushort Channels       = (ushort)channels;
    public uint   SamplesPerSec  = (uint)sampleRate;
    public uint   AvgBytesPerSec = (uint)(sampleRate * channels * bits / 8);
    public ushort BlockAlign     = (ushort)(channels * bits / 8);
    public ushort BitsPerSample  = (ushort)bits;
    public ushort ExtraSize      = 0;
}

[ComImport, Guid("1CB9AD4C-DBFA-4c32-B178-C2F568A703B2"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
internal interface IAudioClient
{
    [PreserveSig] int Initialize(int shareMode, uint streamFlags, long bufferDuration, long periodicity, ref WaveFormatEx format, IntPtr sessionGuid);
    [PreserveSig] int GetBufferSize(out uint frames);
    [PreserveSig] int GetStreamLatency(out long latency);
    [PreserveSig] int GetCurrentPadding(out uint frames);
    [PreserveSig] int IsFormatSupported(int shareMode, IntPtr format, out IntPtr closest);
    [PreserveSig] int GetMixFormat(out IntPtr format);
    [PreserveSig] int GetDevicePeriod(out long defaultPeriod, out long minimumPeriod);
    [PreserveSig] int Start();
    [PreserveSig] int Stop();
    [PreserveSig] int Reset();
    [PreserveSig] int SetEventHandle(IntPtr handle);
    [PreserveSig] int GetService(ref Guid id, [MarshalAs(UnmanagedType.IUnknown)] out object service);
}

[ComImport, Guid("C8ADBD64-E71E-48a0-A4DE-185C395CD317"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
internal interface IAudioCaptureClient
{
    [PreserveSig] int GetBuffer(out IntPtr data, out uint frames, out uint flags, out ulong devicePosition, out ulong qpcPosition);
    [PreserveSig] int ReleaseBuffer(uint frames);
    [PreserveSig] int GetNextPacketSize(out uint frames);
}

[ComImport, Guid("41D949AB-9862-444A-80F6-C261334DA5EB"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
internal interface IActivateAudioInterfaceCompletionHandler
{
    [PreserveSig] int ActivateCompleted(IActivateAudioInterfaceAsyncOperation operation);
}

[ComImport, Guid("72A22D78-CDE4-431D-B8CC-843A71199B6D"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
internal interface IActivateAudioInterfaceAsyncOperation
{
    [PreserveSig] int GetActivateResult(out int activateResult, [MarshalAs(UnmanagedType.IUnknown)] out object activatedInterface);
}

[ComImport, Guid("94ea2b94-e9cc-49e0-c0ff-ee64ca8f5b90"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
internal interface IAgileObject
{
}
