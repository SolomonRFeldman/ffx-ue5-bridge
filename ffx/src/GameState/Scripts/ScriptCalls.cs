using System;
using System.Collections.Generic;

using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: A call a script makes to FFX, with what it hands over: a null where the script works it out.
internal readonly record struct ScriptCall(ushort Function, int?[] Arguments, int NextOffset)
{
    public int? FromTop(int place) => Arguments.Length >= place ? Arguments[^place] : null;
}

// Bot: Reads the calls one script entry point makes, in order. Reads it linearly to its first return, so it has every branch's.
internal static unsafe class ScriptCalls
{
    private const byte OperandFlag = 0x80;

    public static List<ScriptCall> Of(AtelBasicWorker* worker, int entry)
    {
        var calls = new List<ScriptCall>();
        var stack = new List<int?>();

        byte* code = worker->code_ptr;
        byte* end  = code + worker->script_chunk->code_length;
        byte* pc   = code + worker->table_entry_points[entry];
        ReadOnlySpan<int> ints = worker->table_int;

        while (pc < end)
        {
            AtelOp op = ReadOp(ref pc, out ushort operand);
            switch (op)
            {
                case AtelOp.PUSHII: stack.Add((short)operand); break;
                case AtelOp.PUSHI:  stack.Add(ints[operand]);   break;

                case AtelOp.CALL or AtelOp.CALLPOPA:
                    calls.Add(new ScriptCall(operand, [.. stack], (int)(pc - code)));
                    stack.Clear();
                    if (op == AtelOp.CALL) stack.Add(null);
                    break;

                case AtelOp.LABEL or AtelOp.TAG: break;

                default:
                    if (Ends(op)) return calls;
                    if (IsPush(op)) stack.Add(null);
                    else stack.Clear();
                    break;
            }
        }
        return calls;
    }

    public static AtelOp ReadOp(ref byte* pc, out ushort operand)
    {
        var op = (AtelOp)(*pc++);
        operand = 0;
        if (((byte)op & OperandFlag) == 0) return op;

        operand = (ushort)(pc[0] | pc[1] << 8);
        pc += 2;
        return op;
    }

    public static bool Ends(AtelOp op) => op is AtelOp.RTS or AtelOp.RET or AtelOp.RETN or AtelOp.RETT or AtelOp.RETTN or AtelOp.HALT or AtelOp.DRET;

    private static bool IsPush(AtelOp op) => op switch
    {
        AtelOp.PUSHV or AtelOp.PUSHAR or AtelOp.PUSHARP or AtelOp.PUSHA or AtelOp.PUSHX or AtelOp.PUSHY
            or AtelOp.REPUSH or AtelOp.PUSHF or AtelOp.PUSHN or AtelOp.PUSHT or AtelOp.PUSHVP or AtelOp.PUSHFIX
            or AtelOp.PUSHAINTER => true,
        >= AtelOp.PUSHI0 and <= AtelOp.PUSHF9 => true,
        _ => false,
    };
}
