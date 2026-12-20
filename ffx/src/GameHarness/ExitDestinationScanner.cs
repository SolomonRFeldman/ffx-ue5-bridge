using System;
using System.Collections.Generic;

using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: Finds the room transitions (Std 0x11 calls) one script entry point makes, and their (room, entrance) where the
// bytecode pushes constants. Reads the entry linearly to its first return, so it sees every branch's transitions.
internal static unsafe class ExitDestinationScanner
{
    private const byte   OperandFlag    = 0x80;
    private const ushort RoomTransition = 0x0011;

    public static List<ExitDestination> Scan(AtelBasicWorker* worker, int entry)
    {
        var calls = new List<ExitDestination>();
        var stack = new List<int?>();

        byte* code = worker->code_ptr;
        byte* end  = code + worker->script_chunk->code_length;
        byte* pc   = code + worker->table_entry_points[entry];
        ReadOnlySpan<int> ints = worker->table_int;

        while (pc < end)
        {
            var op = (AtelOp)(*pc++);
            ushort operand = 0;
            if (((byte)op & OperandFlag) != 0)
            {
                operand = (ushort)(pc[0] | pc[1] << 8);
                pc += 2;
            }

            switch (op)
            {
                case AtelOp.PUSHII: stack.Add((short)operand); break;
                case AtelOp.PUSHI:  stack.Add(ints[operand]);   break;

                case AtelOp.CALL or AtelOp.CALLPOPA:
                    if (operand == RoomTransition) calls.Add(new ExitDestination(ConstantFromTop(stack, 2), ConstantFromTop(stack, 1)));
                    stack.Clear();
                    if (op == AtelOp.CALL) stack.Add(null);
                    break;

                case AtelOp.RTS or AtelOp.RET or AtelOp.RETN or AtelOp.RETT or AtelOp.RETTN or AtelOp.HALT or AtelOp.DRET:
                    return calls;

                case AtelOp.LABEL or AtelOp.TAG: break;

                default:
                    if (IsPush(op)) stack.Add(null);
                    else stack.Clear();
                    break;
            }
        }
        return calls;
    }

    private static short ConstantFromTop(List<int?> stack, int fromTop)
        => stack.Count >= fromTop && stack[^fromTop] is int value ? (short)value : (short)-1;

    private static bool IsPush(AtelOp op) => op switch
    {
        AtelOp.PUSHV or AtelOp.PUSHAR or AtelOp.PUSHARP or AtelOp.PUSHA or AtelOp.PUSHX or AtelOp.PUSHY
            or AtelOp.REPUSH or AtelOp.PUSHF or AtelOp.PUSHN or AtelOp.PUSHT or AtelOp.PUSHVP or AtelOp.PUSHFIX
            or AtelOp.PUSHAINTER => true,
        >= AtelOp.PUSHI0 and <= AtelOp.PUSHF9 => true,
        _ => false,
    };
}
