using System;
using System.Collections.Generic;
using System.Linq;
using System.Linq.Expressions;
using System.Runtime.CompilerServices;

namespace FfxUe5;

// Bot: Writes a T by its shape, compiled once per type.
internal static class ValueEncoder<T>
{
    public static readonly Action<ValueWriter, T> Write = Compile();

    // Bot: As a channel opens, or its first two sends would stall FFX for milliseconds.
    public static void Prepare() => RuntimeHelpers.RunClassConstructor(typeof(ValueEncoder<T>).TypeHandle);

    // Bot: Run once here, as .NET leaves part of the compiling to the first run. A list's elements have an encoder of their
    // own, so an empty value is enough.
    private static Action<ValueWriter, T> Compile()
    {
        ParameterExpression writer = Expression.Parameter(typeof(ValueWriter));
        ParameterExpression value  = Expression.Parameter(typeof(T));
        Action<ValueWriter, T> write = Expression.Lambda<Action<ValueWriter, T>>(ValueEncoding.Encode(writer, value), writer, value).Compile();
        write(new ValueWriter(), default!);
        return write;
    }
}

internal static class ValueEncoding
{
    public static Expression Encode(ParameterExpression writer, Expression value)
    {
        Type type = value.Type;
        if (type.IsEnum) return Encode(writer, Expression.Convert(value, Enum.GetUnderlyingType(type)));
        if (type == typeof(bool)) return Expression.Call(writer, nameof(ValueWriter.Flag), null, value);
        if (type == typeof(string)) return Expression.Call(writer, nameof(ValueWriter.Text), null, value);
        if (type.IsPrimitive) return Expression.Call(writer, nameof(ValueWriter.Number), [type], value);
        return ValueTypes.ElementOf(type) is Type element ? EncodeList(writer, value, element) : EncodeStruct(writer, value);
    }

    private static Expression EncodeList(ParameterExpression writer, Expression value, Type element)
    {
        if (element.IsPrimitive && element != typeof(bool)) return Expression.Call(writer, nameof(ValueWriter.Numbers), [element], value);

        object encoder = typeof(ValueEncoder<>).MakeGenericType(element).GetField(nameof(ValueEncoder<int>.Write))!.GetValue(null)!;
        return Expression.Call(writer, nameof(ValueWriter.Elements), [element], value, Expression.Constant(encoder));
    }

    private static Expression EncodeStruct(ParameterExpression writer, Expression value)
    {
        ParameterExpression copy = Expression.Variable(value.Type);
        IEnumerable<Expression> fields = ValueTypes.MembersOf(value.Type).Select(member => Encode(writer, Expression.MakeMemberAccess(copy, member.Info)));
        return Expression.Block([copy], fields.Prepend(Expression.Assign(copy, value)));
    }
}
