using System.IO.MemoryMappedFiles;
using System.Text;

using Fahrenheit;

namespace FfxUe5;

// Bot: UE5 editor -> mod request channel for on-demand level geometry extraction. The requester
// writes the cluster and output paths then bumps RequestSeq; the mod answers by writing
// ResponseCode first, then ResponseSeq = RequestSeq.
internal sealed class LevelExtractChannel
{
    public const string MmfName = "FFX_UE5_LevelExtract";
    public const int    MmfSize = 4096;

    private const int OffRequestSeq   = 0;
    private const int OffResponseSeq  = 4;
    private const int OffResponseCode = 8;
    private const int OffClusterLen   = 12;
    private const int OffOutputLen    = 14;
    private const int OffText         = 16;

    public enum ResponseCode : uint { None = 0, Success = 1, NoData = 2, NotReady = 3, Error = 4 }

    private readonly SharedMemoryChannel _channel = new();

    private uint _handledSeq;

    public void Open(FhLogger logger)
        => _channel.Open(MmfName, MmfSize, MemoryMappedFileAccess.ReadWrite, logger);

    public bool IsOpen => _channel.IsOpen;

    public bool TryReadRequest(out string clusterPath, out string outputPath)
    {
        clusterPath = string.Empty;
        outputPath  = string.Empty;
        if (!_channel.IsOpen) return false;

        uint seq = _channel.ReadUInt32(OffRequestSeq);
        if (seq == 0 || seq == _handledSeq) return false;

        _handledSeq = seq;

        int clusterLength = _channel.ReadUInt16(OffClusterLen);
        int outputLength  = _channel.ReadUInt16(OffOutputLen);

        if (clusterLength <= 0 || outputLength <= 0 || OffText + clusterLength + outputLength > MmfSize)
        {
            Respond(ResponseCode.Error);
            return false;
        }

        byte[] text = new byte[clusterLength + outputLength];
        _channel.ReadBytes(OffText, text, text.Length);

        clusterPath = Encoding.UTF8.GetString(text, 0, clusterLength);
        outputPath  = Encoding.UTF8.GetString(text, clusterLength, outputLength);
        return true;
    }

    public void Respond(ResponseCode code)
    {
        if (!_channel.IsOpen) return;

        _channel.WriteUInt32(OffResponseCode, (uint)code);
        _channel.WriteUInt32(OffResponseSeq, _handledSeq);
    }
}
