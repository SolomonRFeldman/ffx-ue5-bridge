using System;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: Clip record header as FFX's set-motion (0x839B80) and channel init (0x839980) read it.
// Offsets are relative to the record. ExtraOffset is only meaningful when ExtraCount is non-zero.
[StructLayout(LayoutKind.Sequential, Pack = 1)]
internal readonly struct MotionClipHeader
{
    public readonly short Frames;
    public readonly short Bones;
    public readonly short Rate;
    public readonly short ExtraCount;
    public readonly uint  BitsOffset;
    public readonly uint  DataOffset;
    public readonly uint  ExtraOffset;
}

internal sealed record MotionClip(int Index, nint Record, nint Markers, MotionClipHeader Header, byte[] Bytes);

// Bot: Reads one clip record and sizes it by walking its 2-bit channel types, 9 channels per bone:
// type 2 holds one s16 constant, type 3 a stream led by its s16 byte length. Offsets are record-relative,
// so the copied bytes are self-contained.
internal static unsafe class MotionClipReader
{
    private const int MinHeaderBytes  = 0x10;
    private const int ChannelsPerBone = 9;
    private const int ChannelsPerPair = 32;
    private const int BitPairBytes    = 8;

    private const int ChannelConstant = 2;
    private const int ChannelStream   = 3;

    // Bot: False for a record with no channel bits (m4001_g1 clip 0).
    public static bool TryRead(int index, nint record, nint markers, out MotionClip? clip, out string error)
    {
        clip  = null;
        error = string.Empty;

        MotionClipHeader header = *(MotionClipHeader*)record;
        if (header.BitsOffset < MinHeaderBytes)
        {
            error = $"bits offset 0x{header.BitsOffset:X}";
            return false;
        }

        clip = new MotionClip(index, record, markers, header, new ReadOnlySpan<byte>((void*)record, Measure(record, header)).ToArray());
        return true;
    }

    private static int Measure(nint record, MotionClipHeader header)
    {
        int channels = header.Bones * ChannelsPerBone;
        int bitBytes = (channels + ChannelsPerPair - 1) / ChannelsPerPair * BitPairBytes;

        ReadOnlySpan<byte> bits = new((void*)(record + (nint)header.BitsOffset), bitBytes);
        long cursor = header.DataOffset;

        // Bot: FFX advances a stream in s16 units (len / 2), so an odd length drops its last byte.
        for (int channel = 0; channel < channels; ++channel)
        {
            int type = ChannelType(bits, channel);
            if      (type == ChannelConstant) cursor += sizeof(short);
            else if (type == ChannelStream)   cursor += *(short*)(record + (nint)cursor) / sizeof(short) * sizeof(short);
        }

        return (int)Math.Max(cursor, header.BitsOffset + bitBytes);
    }

    public static int ChannelType(ReadOnlySpan<byte> bits, int channel)
    {
        ulong pair = BitConverter.ToUInt64(bits.Slice(channel / ChannelsPerPair * BitPairBytes, BitPairBytes));
        return (int)(pair >> (channel % ChannelsPerPair * 2)) & 3;
    }
}
