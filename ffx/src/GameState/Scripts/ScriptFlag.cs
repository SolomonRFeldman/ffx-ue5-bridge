using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: One bit of a script's variable in the save.
internal readonly unsafe record struct ScriptFlag(AtelScriptVar Variable, int Element, int Mask)
{
    // Bot: The save's variables, as FUN_0086c2e0 finds them.
    private const int OffsetSaveVariables = 0x2C;

    // Bot: A descriptor's low 24 bits are the offset, bits 25-27 where from (0 the save), 28-31 the type.
    private const uint OffsetMask    = 0xFFFFFF;
    private const int  LocationShift = 25;
    private const uint LocationMask  = 7;
    private const uint InSave        = 0;

    // Bot: The first a script sets from an offset of its code on, up to its return; null when it sets none, or works out which. The compiler
    // writes it "index, dup, push variable, mask, or, pop variable", without the index and dup for one that is no array.
    public static ScriptFlag? FirstSetFrom(AtelBasicWorker* worker, int offset)
    {
        byte* pc  = worker->code_ptr + offset;
        byte* end = worker->code_ptr + worker->script_chunk->code_length;

        var last = new (AtelOp Op, ushort Operand)[5];
        while (pc < end)
        {
            AtelOp op = ScriptCalls.ReadOp(ref pc, out ushort operand);
            if (ScriptCalls.Ends(op)) return null;
            if (op is AtelOp.LABEL or AtelOp.TAG) continue;

            bool sets = op is AtelOp.POPV or AtelOp.POPAR && last[4].Op == AtelOp.OR && last[3].Op == AtelOp.PUSHII;
            AtelScriptVar variable = sets ? worker->table_var[operand] : default;
            if (sets && (variable.lo >> LocationShift & LocationMask) == InSave)
            {
                if (op == AtelOp.POPV) return new ScriptFlag(variable, 0, last[3].Operand);
                return last[0].Op == AtelOp.PUSHII ? new ScriptFlag(variable, last[0].Operand, last[3].Operand) : null;
            }

            last = [last[1], last[2], last[3], last[4], (op, operand)];
        }
        return null;
    }

    public bool IsSet(AtelWorkerController* controller)
    {
        byte* variable = *(byte**)((byte*)controller + OffsetSaveVariables) + (Variable.lo & OffsetMask);
        int value = Variable.type switch
        {
            AtelScriptVarType.U8  or AtelScriptVarType.I8  => variable[Element],
            AtelScriptVarType.U16 or AtelScriptVarType.I16 => ((ushort*)variable)[Element],
            _                                              => ((int*)variable)[Element],
        };
        return (value & Mask) != 0;
    }
}
