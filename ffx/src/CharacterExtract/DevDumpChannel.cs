using System.IO.MemoryMappedFiles;

using Fahrenheit;

namespace FfxUe5;

// Bot: UE5 editor -> mod request channel for the whole-game dev dump, served to the plugin's
// FFXSourceDumpClient.h. The requester bumps RequestSeq; the mod publishes progress while it works, then
// writes ResponseCode and finally ResponseSeq.
internal sealed class DevDumpChannel
{
    public const string MmfName = "FFX_UE5_DevDump";
    public const int    MmfSize = 64;

    private const uint LayoutVersion = 1;

    private const int OffLayoutVersion = 0;
    private const int OffRequestSeq    = 4;
    private const int OffResponseSeq   = 8;
    private const int OffResponseCode  = 12;
    private const int OffDone          = 16;
    private const int OffTotal         = 20;
    private const int OffClips         = 24;
    private const int OffErrors        = 28;
    private const int OffSkeletons     = 32;

    public enum ResponseCode : uint { None = 0, Success = 1, NotReady = 3, Error = 4 }

    private readonly SharedMemoryChannel _channel = new();

    private uint _handledSeq;

    // Bot: The editor keeps the section alive across game restarts, so a request already in it is an old
    // one, never a new request.
    public void Open(FhLogger logger)
    {
        _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);
        _handledSeq = _channel.ReadUInt32(OffRequestSeq);
        _channel.WriteUInt32(OffLayoutVersion, LayoutVersion);
    }

    public bool TryTakeRequest()
    {
        if (!_channel.IsOpen) return false;

        uint seq = _channel.ReadUInt32(OffRequestSeq);
        if (seq == 0 || seq == _handledSeq) return false;

        _handledSeq = seq;
        return true;
    }

    public void Progress(MotionBankDump motion, ModelSkeletonDump skeletons)
    {
        _channel.WriteUInt32(OffDone,      (uint)(motion.Done + skeletons.Done));
        _channel.WriteUInt32(OffTotal,     (uint)(motion.Total + skeletons.Total));
        _channel.WriteUInt32(OffClips,     (uint)motion.Clips);
        _channel.WriteUInt32(OffErrors,    (uint)motion.Errors);
        _channel.WriteUInt32(OffSkeletons, (uint)skeletons.Written);
    }

    public void Respond(ResponseCode code)
    {
        _channel.WriteUInt32(OffResponseCode, (uint)code);
        _channel.WriteUInt32(OffResponseSeq, _handledSeq);
    }
}
