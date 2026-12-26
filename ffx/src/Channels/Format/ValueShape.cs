using System;
using System.Collections.Generic;
using System.Linq;

namespace FfxUe5;

// Bot: Values on the wire: field names and types cross once as a shape, then values follow it field by field with no padding.
// Mirrored by the plugin's FFXValueShape.h.
internal enum ValueKind : byte
{
    Bool = 1, Int8, UInt8, Int16, UInt16, Int32, UInt32, Int64, UInt64, Float, Double,
    Text,   // Bot: an int32 count of UTF-8 bytes, then the bytes
    List,   // Bot: an int32 count of elements, then the elements
    Struct,
}

internal sealed record ValueField(string Name, ValueShape Shape);

// Bot: The shape of a value: a list has an Element, a struct its Fields in the order they are sent.
internal sealed class ValueShape
{
    public ValueKind                 Kind    { get; }
    public ValueShape?               Element { get; }
    public IReadOnlyList<ValueField> Fields  { get; }

    private ValueShape(ValueKind kind, ValueShape? element = null, IReadOnlyList<ValueField>? fields = null)
    {
        Kind    = kind;
        Element = element;
        Fields  = fields ?? [];
    }

    public static ValueShape Of(Type type) => Of(type, []);

    private static ValueShape Of(Type type, Type[] within)
    {
        if (ValueTypes.TryGetSimpleKind(type, out ValueKind kind)) return new ValueShape(kind);
        if (within.Contains(type)) throw new NotSupportedException($"{type.Name} contains itself");

        Type[] nested = [.. within, type];
        if (ValueTypes.ElementOf(type) is Type element) return new ValueShape(ValueKind.List, Of(element, nested));
        if (!ValueTypes.IsStruct(type))
            throw new NotSupportedException($"{type.Name} can't be sent; use numbers, bools, enums, strings, arrays, lists and structs of them");

        ValueField[] fields = [.. ValueTypes.MembersOf(type).Select(member => new ValueField(member.Name, Of(member.Type, nested)))];
        if (fields.Length == 0) throw new NotSupportedException($"{type.Name} has no public fields or settable properties to send");
        return new ValueShape(ValueKind.Struct, fields: fields);
    }

    public void Write(ValueWriter writer)
    {
        writer.Number((byte)Kind);
        Element?.Write(writer);
        if (Kind != ValueKind.Struct) return;

        writer.Number(Fields.Count);
        foreach (ValueField field in Fields)
        {
            writer.Text(field.Name);
            field.Shape.Write(writer);
        }
    }

    public static ValueShape Read(ValueReader reader)
    {
        var kind = (ValueKind)reader.Number<byte>();
        if (kind == ValueKind.List) return new ValueShape(kind, Read(reader));
        if (kind != ValueKind.Struct) return new ValueShape(kind);

        var fields = new ValueField[reader.Count()];
        for (int index = 0; index < fields.Length; index++) fields[index] = new ValueField(reader.Text(), Read(reader));
        return new ValueShape(kind, fields: fields);
    }

    public override string ToString() => Kind switch
    {
        ValueKind.List   => $"list of {Element}",
        ValueKind.Struct => "struct",
        _                => Kind.ToString().ToLowerInvariant(),
    };
}
