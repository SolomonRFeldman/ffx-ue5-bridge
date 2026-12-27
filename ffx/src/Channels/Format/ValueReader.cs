using System;
using System.IO;
using System.Numerics;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;
using System.Text;

namespace FfxUe5;

// Bot: Reads what a ValueWriter, or the plugin's, packed. Throws InvalidDataException when the bytes run out.
internal sealed class ValueReader(ReadOnlyMemory<byte> bytes)
{
    private int _at;

    public T Number<T>() where T : unmanaged => Unsafe.ReadUnaligned<T>(in Take(Unsafe.SizeOf<T>())[0]);

    // Bot: An enum's number, whose type may be narrower here than where it's sent.
    public TWanted EnumNumber<TSent, TWanted>(string path) where TSent : unmanaged, INumberBase<TSent> where TWanted : unmanaged, INumberBase<TWanted>
    {
        TSent sent = Number<TSent>();
        try { return TWanted.CreateChecked(sent); }
        catch (OverflowException) { throw new InvalidDataException($"{path} is an enum too small here for {sent}"); }
    }

    public bool Flag() => Number<byte>() != 0;

    public string Text() => Encoding.UTF8.GetString(Take(Number<int>()));

    // Bot: Every element takes a byte at least, so a count can't pass what is left.
    public int Count()
    {
        int count = Number<int>();
        if (count < 0 || count > bytes.Length - _at) throw new InvalidDataException($"a list claims {count} elements in {bytes.Length - _at} bytes");
        return count;
    }

    public T[] Numbers<T>() where T : unmanaged
    {
        var values = new T[Count()];
        Take(checked(values.Length * Unsafe.SizeOf<T>())).CopyTo(MemoryMarshal.AsBytes(values.AsSpan()));
        return values;
    }

    public T[] Elements<T>(Func<ValueReader, T> read)
    {
        var values = new T[Count()];
        for (int index = 0; index < values.Length; index++) values[index] = read(this);
        return values;
    }

    public void Skip(ValueShape shape)
    {
        switch (shape.Kind)
        {
            case ValueKind.Text:
                Take(Number<int>());
                break;
            case ValueKind.List:
                for (int left = Count(); left > 0; left--) Skip(shape.Element!);
                break;
            case ValueKind.Struct:
                foreach (ValueField field in shape.Fields) Skip(field.Shape);
                break;
            default:
                Take(SizeOf(shape.Kind));
                break;
        }
    }

    private static int SizeOf(ValueKind kind) => kind switch
    {
        ValueKind.Bool or ValueKind.Int8 or ValueKind.UInt8     => 1,
        ValueKind.Int16 or ValueKind.UInt16                     => 2,
        ValueKind.Int32 or ValueKind.UInt32 or ValueKind.Float  => 4,
        ValueKind.Int64 or ValueKind.UInt64 or ValueKind.Double => 8,
        _ => throw new InvalidDataException($"unknown kind {kind}"),
    };

    private ReadOnlySpan<byte> Take(int count)
    {
        if (count < 0 || count > bytes.Length - _at) throw new InvalidDataException($"a value of {count} bytes runs past the {bytes.Length - _at} left");
        ReadOnlySpan<byte> taken = bytes.Span.Slice(_at, count);
        _at += count;
        return taken;
    }
}
