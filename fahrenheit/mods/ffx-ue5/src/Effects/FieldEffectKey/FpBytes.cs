using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Security.Cryptography;
using System.Text;

namespace FfxUe5;

// Bot: Byte helpers for the definition key: slices clamp and wrap negative bounds, and a slice assignment may
// change the length.
internal static class FpBytes
{
    private static readonly byte[] PartSeparator = [0];

    public static byte[] Slice(ReadOnlySpan<byte> data, long start, long end)
    {
        (int from, int to) = Bounds(data.Length, start, end);
        return data[from..to].ToArray();
    }

    public static byte[] Assign(byte[] data, long start, long end, ReadOnlySpan<byte> value)
    {
        (int from, int to) = Bounds(data.Length, start, end);
        var result = new byte[data.Length - (to - from) + value.Length];
        data.AsSpan(0, from).CopyTo(result);
        value.CopyTo(result.AsSpan(from));
        data.AsSpan(to).CopyTo(result.AsSpan(from + value.Length));
        return result;
    }

    public static uint U32(ReadOnlySpan<byte> data, long position) => BinaryPrimitives.ReadUInt32LittleEndian(data.Slice(checked((int)position), 4));
    public static int I32(ReadOnlySpan<byte> data, long position) => BinaryPrimitives.ReadInt32LittleEndian(data.Slice(checked((int)position), 4));
    public static ushort U16(ReadOnlySpan<byte> data, long position) => BinaryPrimitives.ReadUInt16LittleEndian(data.Slice(checked((int)position), 2));
    public static short I16(ReadOnlySpan<byte> data, long position) => BinaryPrimitives.ReadInt16LittleEndian(data.Slice(checked((int)position), 2));
    public static ulong U64(ReadOnlySpan<byte> data, long position) => BinaryPrimitives.ReadUInt64LittleEndian(data.Slice(checked((int)position), 8));

    public static byte[] Ascii(string text) => Encoding.UTF8.GetBytes(text);

    // Bot: Python's "%x": a negative number is a minus sign and its magnitude.
    public static string PythonHex(long value) => value < 0 ? "-" + (-value).ToString("x") : value.ToString("x");

    public static byte[] Concat(params byte[][] parts)
    {
        int length = 0;
        foreach (byte[] part in parts) length += part.Length;
        var result = new byte[length];
        int at = 0;
        foreach (byte[] part in parts)
        {
            part.CopyTo(result, at);
            at += part.Length;
        }
        return result;
    }

    // Bot: SHA-1 over every part, each followed by a zero byte; the first 16 hex digits (digest() in the tool).
    public static string Digest(IEnumerable<byte[]> parts)
    {
        using var hash = IncrementalHash.CreateHash(HashAlgorithmName.SHA1);
        foreach (byte[] part in parts)
        {
            hash.AppendData(part);
            hash.AppendData(PartSeparator);
        }
        return Convert.ToHexString(hash.GetHashAndReset()).ToLowerInvariant()[..16];
    }

    private static (int From, int To) Bounds(int length, long start, long end)
    {
        long from = start < 0 ? Math.Max(0, start + length) : Math.Min(start, length);
        long to = end < 0 ? Math.Max(0, end + length) : Math.Min(end, length);
        return ((int)from, (int)Math.Max(from, to));
    }
}
