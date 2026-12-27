using System;
using System.Collections.Generic;
using System.Linq;
using System.Linq.Expressions;
using System.Reflection;

namespace FfxUe5;

// Bot: What a struct asks for that the sent shape can't give.
internal sealed class ValueMismatchException(string message) : Exception(message);

// Bot: Compiles a reader that fills a struct from values of a sent shape, matching fields by name and passing over those
// the struct doesn't ask for.
internal static class ValueDecoder
{
    public static Func<ValueReader, T> For<T>(ValueShape sent) => (Func<ValueReader, T>)Compile(sent, typeof(T), typeof(T).Name);

    // Bot: Throws NotSupportedException when no sent shape could fill T.
    public static void Check<T>() => For<T>(ValueShape.Of(typeof(T)));

    private static Delegate Compile(ValueShape sent, Type wanted, string path)
    {
        ParameterExpression reader = Expression.Parameter(typeof(ValueReader));
        return Expression.Lambda(typeof(Func<,>).MakeGenericType(typeof(ValueReader), wanted), Decode(reader, sent, wanted, path), reader).Compile();
    }

    private static Expression Decode(ParameterExpression reader, ValueShape sent, Type wanted, string path)
    {
        if (ValueTypes.TryGetSimpleKind(wanted, out ValueKind kind))
        {
            if (!ValueTypes.Fits(sent.Kind, kind))
            {
                if (!wanted.IsEnum || !ValueTypes.IsInteger(sent.Kind)) throw Mismatch(sent, wanted, path);
                Type[] sizes = [ValueTypes.SimpleType(sent.Kind), ValueTypes.SimpleType(kind)];
                return Expression.Convert(Expression.Call(reader, nameof(ValueReader.EnumNumber), sizes, Expression.Constant(path)), wanted);
            }
            if (kind == ValueKind.Text) return Expression.Call(reader, nameof(ValueReader.Text), null);
            if (kind == ValueKind.Bool) return Expression.Call(reader, nameof(ValueReader.Flag), null);
            return Expression.Convert(Expression.Call(reader, nameof(ValueReader.Number), [ValueTypes.SimpleType(sent.Kind)]), wanted);
        }
        if (ValueTypes.ElementOf(wanted) is Type element)
        {
            if (sent.Kind != ValueKind.List) throw Mismatch(sent, wanted, path);
            return DecodeList(reader, sent.Element!, wanted, element, path);
        }
        if (sent.Kind != ValueKind.Struct) throw Mismatch(sent, wanted, path);
        return DecodeStruct(reader, sent, wanted, path);
    }

    private static Expression DecodeList(ParameterExpression reader, ValueShape sent, Type wanted, Type element, string path)
    {
        bool sameNumbers = element.IsPrimitive && element != typeof(bool) && ValueTypes.TryGetSimpleKind(element, out ValueKind kind) && kind == sent.Kind;
        Expression elements = sameNumbers
            ? Expression.Call(reader, nameof(ValueReader.Numbers), [element])
            : Expression.Call(reader, nameof(ValueReader.Elements), [element], Expression.Constant(Compile(sent, element, $"{path}[]")));

        return wanted.IsArray ? elements : Expression.New(wanted.GetConstructor([typeof(IEnumerable<>).MakeGenericType(element)])!, elements);
    }

    private static Expression DecodeStruct(ParameterExpression reader, ValueShape sent, Type wanted, string path)
    {
        ParameterExpression result = Expression.Variable(wanted);
        List<Expression> steps = [Expression.Assign(result, Expression.Default(wanted))];
        List<ValueMember> missing = [.. ValueTypes.MembersOf(wanted)];

        foreach (ValueField field in sent.Fields)
        {
            int index = missing.FindIndex(member => ValueTypes.IsNamed(member.Name, field));
            if (index < 0)
            {
                steps.Add(Expression.Call(reader, nameof(ValueReader.Skip), null, Expression.Constant(field.Shape)));
                continue;
            }
            ValueMember member = missing[index];
            missing.RemoveAt(index);
            if (member.Info is FieldInfo { IsInitOnly: true }) throw new NotSupportedException($"{path}.{member.Name} is readonly");
            steps.Add(Expression.Assign(Expression.MakeMemberAccess(result, member.Info), Decode(reader, field.Shape, member.Type, $"{path}.{member.Name}")));
        }
        if (missing.Count > 0) throw new ValueMismatchException($"{path} asks for {string.Join(", ", missing.Select(member => member.Name))}, which isn't sent");

        steps.Add(result);
        return Expression.Block([result], steps);
    }

    private static ValueMismatchException Mismatch(ValueShape sent, Type wanted, string path)
        => new($"{path} is {wanted.Name} here but {sent} where it's sent");
}
