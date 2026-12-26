using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace FfxUe5;

// Bot: Values packed one after another into a buffer that grows and is reused.
internal sealed class ValueWriter
{
    private byte[] _bytes = new byte[256];

    public int Length { get; private set; }

    public ReadOnlySpan<byte> Written => _bytes.AsSpan(0, Length);
    public byte[] Buffer => _bytes;

    public void Reset() => Length = 0;

    public void Number<T>(T value) where T : unmanaged => Unsafe.WriteUnaligned(ref Reserve(Unsafe.SizeOf<T>()), value);

    public void Flag(bool value) => Number(value ? (byte)1 : (byte)0);

    public void Text(string? text)
    {
        text ??= "";
        int length = Encoding.UTF8.GetByteCount(text);
        Number(length);
        if (length > 0) Encoding.UTF8.GetBytes(text, MemoryMarshal.CreateSpan(ref Reserve(length), length));
    }

    public void Bytes(ReadOnlySpan<byte> bytes)
    {
        if (bytes.Length > 0) bytes.CopyTo(MemoryMarshal.CreateSpan(ref Reserve(bytes.Length), bytes.Length));
    }

    public void Numbers<T>(T[]? values) where T : unmanaged => Numbers<T>(values.AsSpan());
    public void Numbers<T>(List<T>? values) where T : unmanaged => Numbers<T>(CollectionsMarshal.AsSpan(values));

    public void Elements<T>(T[]? values, Action<ValueWriter, T> write) => Elements<T>(values.AsSpan(), write);
    public void Elements<T>(List<T>? values, Action<ValueWriter, T> write) => Elements<T>(CollectionsMarshal.AsSpan(values), write);

    private void Numbers<T>(ReadOnlySpan<T> values) where T : unmanaged
    {
        Number(values.Length);
        Bytes(MemoryMarshal.AsBytes(values));
    }

    private void Elements<T>(ReadOnlySpan<T> values, Action<ValueWriter, T> write)
    {
        Number(values.Length);
        foreach (T value in values) write(this, value);
    }

    private ref byte Reserve(int count)
    {
        int at = Length;
        if (at + count > _bytes.Length) Array.Resize(ref _bytes, Math.Max(at + count, _bytes.Length * 2));
        Length = at + count;
        return ref _bytes[at];
    }
}
