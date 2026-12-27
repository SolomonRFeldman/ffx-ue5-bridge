using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;

namespace FfxUe5;

internal readonly record struct ValueMember(string Name, Type Type, MemberInfo Info);

// Bot: Which C# types a channel can carry, and what of them crosses.
internal static class ValueTypes
{
    private static readonly Dictionary<Type, ValueKind> SimpleKinds = new()
    {
        [typeof(bool)]  = ValueKind.Bool,
        [typeof(sbyte)] = ValueKind.Int8,   [typeof(byte)]   = ValueKind.UInt8,
        [typeof(short)] = ValueKind.Int16,  [typeof(ushort)] = ValueKind.UInt16,
        [typeof(int)]   = ValueKind.Int32,  [typeof(uint)]   = ValueKind.UInt32,
        [typeof(long)]  = ValueKind.Int64,  [typeof(ulong)]  = ValueKind.UInt64,
        [typeof(float)] = ValueKind.Float,  [typeof(double)] = ValueKind.Double,
        [typeof(string)] = ValueKind.Text,
    };

    private static readonly Dictionary<ValueKind, Type> SimpleTypes = SimpleKinds.ToDictionary(pair => pair.Value, pair => pair.Key);

    public static bool TryGetSimpleKind(Type type, out ValueKind kind)
        => SimpleKinds.TryGetValue(type.IsEnum ? Enum.GetUnderlyingType(type) : type, out kind);

    public static Type SimpleType(ValueKind kind) => SimpleTypes[kind];

    public static Type? ElementOf(Type type)
    {
        if (type.IsSZArray) return type.GetElementType();
        return type.IsGenericType && type.GetGenericTypeDefinition() == typeof(List<>) ? type.GetGenericArguments()[0] : null;
    }

    public static bool IsStruct(Type type) => type is { IsValueType: true, IsPrimitive: false, IsEnum: false } && Nullable.GetUnderlyingType(type) is null;

    // Bot: A struct's public fields, or, when it has none, as a record struct, the public properties that can be set.
    public static ValueMember[] MembersOf(Type type)
    {
        const BindingFlags Public = BindingFlags.Instance | BindingFlags.Public;

        FieldInfo[] fields = type.GetFields(Public);
        if (fields.Length > 0) return [.. fields.OrderBy(field => field.MetadataToken).Select(field => new ValueMember(field.Name, field.FieldType, field))];

        return [.. type.GetProperties(Public)
            .Where(property => property is { CanRead: true, CanWrite: true } && property.GetIndexParameters().Length == 0)
            .OrderBy(property => property.MetadataToken)
            .Select(property => new ValueMember(property.Name, property.PropertyType, property))];
    }

    // Bot: UE5 matches names without case, and starts its bools with a b.
    public static bool IsNamed(string member, ValueField field)
        => member.Equals(field.Name, StringComparison.OrdinalIgnoreCase)
        || (field.Shape.Kind == ValueKind.Bool && ("b" + member).Equals(field.Name, StringComparison.OrdinalIgnoreCase));

    // Bot: Whether every value of a kind fits another. A double may round to a float, as UE5's positions are doubles.
    public static bool Fits(ValueKind sent, ValueKind wanted)
    {
        if (sent == wanted || (sent == ValueKind.Double && wanted == ValueKind.Float)) return true;
        if (sent is < ValueKind.Int8 or > ValueKind.Float || wanted is < ValueKind.Int8 or > ValueKind.Double) return false;

        (int sentBits, bool sentSigned)     = ExactIntegers(sent);
        (int wantedBits, bool wantedSigned) = ExactIntegers(wanted);
        if (sent == ValueKind.Float) return wanted == ValueKind.Double;
        return sentBits <= wantedBits && (wantedSigned || !sentSigned);
    }

    public static bool IsInteger(ValueKind kind) => kind is >= ValueKind.Int8 and <= ValueKind.UInt64;

    // Bot: The bits of magnitude a kind holds every integer of, and whether it has negative ones.
    private static (int Bits, bool Signed) ExactIntegers(ValueKind kind) => kind switch
    {
        ValueKind.Int8   => (7, true),   ValueKind.UInt8  => (8, false),
        ValueKind.Int16  => (15, true),  ValueKind.UInt16 => (16, false),
        ValueKind.Int32  => (31, true),  ValueKind.UInt32 => (32, false),
        ValueKind.Int64  => (63, true),  ValueKind.UInt64 => (64, false),
        ValueKind.Float  => (24, true),  _                => (53, true),
    };
}
