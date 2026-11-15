using System.Collections.Generic;

using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: An atel call in a script chunk's code: its code-relative position, call id, and the values pushed since the
// previous call, oldest first (null where an instruction other than PUSHII produced one).
internal sealed record AtelCallSite(long Position, ushort CallId, IReadOnlyList<int?> Pushes)
{
    // Bot: The last count pushes, the call's arguments in call order; null where the script computes one.
    public int?[] LastArgs(int count)
    {
        var args = new int?[count];
        int first = Pushes.Count - count;
        for (int i = 0; i < count; i++) args[i] = first + i >= 0 ? Pushes[first + i] : null;
        return args;
    }
}

// Bot: Decodes an atel script chunk's code in order. An instruction is an opcode byte with a 16-bit operand when bit
// 7 is set; CALL and CALLPOPA name the call in their operand.
internal static unsafe class AtelCallDecoder
{
    private const byte OpPushII   = 0xAE;
    private const byte OpCall     = 0xB5;
    private const byte OpCallPopA = 0xD8;
    private const byte OperandBit = 0x80;
    private const int  WideSize   = 3;

    // Bot: Null when the chunk's code does not fit in the file.
    public static List<AtelCallSite>? Calls(byte* file, int length, int chunkOffset)
    {
        if (chunkOffset < 0 || chunkOffset + sizeof(AtelScriptChunk) > length) return null;

        AtelScriptChunk* chunk = (AtelScriptChunk*)(file + chunkOffset);
        long codeStart = chunkOffset + (long)chunk->offset_code;
        long codeEnd   = codeStart + chunk->code_length;
        if (codeEnd > length) return null;

        var calls = new List<AtelCallSite>();
        var pushes = new List<int?>();
        for (long at = codeStart; at < codeEnd;)
        {
            byte op = file[at];
            bool wide = (op & OperandBit) != 0;
            if (wide && at + WideSize > codeEnd) return null;
            short operand = wide ? *(short*)(file + at + 1) : (short)0;

            if (op is OpCall or OpCallPopA)
            {
                calls.Add(new AtelCallSite(at - codeStart, (ushort)operand, pushes.ToArray()));
                pushes.Clear();
            }
            else
            {
                pushes.Add(op == OpPushII ? operand : null);
            }
            at += wide ? WideSize : 1;
        }
        return calls;
    }
}
