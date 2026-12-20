using System;
using System.Collections.Generic;

using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: A script save variable an event file touches: the constants it compares it with ("== 1", ">= 210") and the
// constants it stores in it ("?" where the script computes the value). Elements above 1 make it an array, whose
// indexed reads and writes aren't read: their element and value depend on the index the script pushes.
internal sealed record ScriptSaveVariableUse(int Offset, AtelScriptVarType Type, SortedSet<string> Compared, SortedSet<string> Stored)
{
    public uint Elements { get; set; } = 1;
}

// Bot: Reads which script save variables an event file's code compares and stores, from its one var table (shared by
// every worker) and its code. A compare is a plain var push and a constant push, either order, then the compare opcode,
// whose left operand is the first push: "210 >= var" is listed as "<= 210", and a bit test with the constant first is
// skipped. A store is a constant push then a plain var pop. Array pushes and pops (PUSHAR, POPAR) are skipped.
internal static unsafe class ScriptSaveVariableScanner
{
    private const int EventChunkSlot = 4;
    private const int WorkerOffsetTable = 0x38;
    private const byte OperandBit = 0x80;
    private const int WideSize = 3;

    private static readonly Dictionary<AtelOp, string> Comparisons = new()
    {
        [AtelOp.EQ] = "==", [AtelOp.NE] = "!=",
        [AtelOp.GTU] = ">", [AtelOp.GT] = ">", [AtelOp.LSU] = "<", [AtelOp.LS] = "<",
        [AtelOp.GTEU] = ">=", [AtelOp.GTE] = ">=", [AtelOp.LSEU] = "<=", [AtelOp.LSE] = "<=",
        [AtelOp.BON] = "bit on", [AtelOp.BOFF] = "bit off",
    };

    // Bot: The same relation with its operands swapped; bit tests have none.
    private static readonly Dictionary<string, string> Mirrored = new()
    {
        ["=="] = "==", ["!="] = "!=", [">"] = "<", ["<"] = ">", [">="] = "<=", ["<="] = ">=",
    };

    private readonly record struct Insn(AtelOp Op, short Operand);

    // Bot: Null when the file isn't an event script FFX's layout describes.
    public static Dictionary<int, ScriptSaveVariableUse>? Scan(byte* file, int length)
    {
        if (length < EventChunkSlot + sizeof(int) || !new ReadOnlySpan<byte>(file, 4).SequenceEqual("EV01"u8)) return null;
        int chunkOffset = *(int*)(file + EventChunkSlot);
        if (chunkOffset < 0 || chunkOffset + sizeof(AtelScriptChunk) + 4 > length) return null;

        AtelScriptChunk* chunk = (AtelScriptChunk*)(file + chunkOffset);
        long header = chunkOffset + (long)*(uint*)(file + chunkOffset + WorkerOffsetTable);
        if (header + sizeof(AtelScriptHeader) > length) return null;
        AtelScriptHeader* script = (AtelScriptHeader*)(file + header);

        long varTable = chunkOffset + (long)script->offset_var_table;
        long intTable = chunkOffset + (long)script->offset_int_table;
        long codeStart = chunkOffset + (long)chunk->offset_code;
        long codeEnd = codeStart + chunk->code_length;
        if (varTable + sizeof(AtelScriptVar) * (long)script->var_count > length || codeEnd > length) return null;

        var saveVars = new Dictionary<int, ScriptSaveVariableUse>();
        var useByVarIndex = new Dictionary<int, ScriptSaveVariableUse>();
        for (int i = 0; i < script->var_count; i++)
        {
            AtelScriptVar* var = (AtelScriptVar*)(file + varTable) + i;
            if (var->location != AtelScriptVarLocation.SaveData) continue;
            int offset = (int)(var->lo & 0xFFFFFF);
            if (!saveVars.TryGetValue(offset, out ScriptSaveVariableUse? use))
                saveVars[offset] = use = new ScriptSaveVariableUse(offset, var->type, new SortedSet<string>(StringComparer.Ordinal), new SortedSet<string>(StringComparer.Ordinal));
            use.Elements = Math.Max(use.Elements, var->element_count);
            useByVarIndex[i] = use;
        }

        int? Constant(Insn insn)
        {
            if (insn.Op == AtelOp.PUSHII) return insn.Operand;
            if (insn.Op == AtelOp.PUSHI && intTable + 4L * (ushort)insn.Operand + 4 <= length) return *(int*)(file + intTable + 4L * (ushort)insn.Operand);
            return null;
        }
        ScriptSaveVariableUse? SaveVar(Insn insn) =>
            insn.Op == AtelOp.PUSHV && useByVarIndex.TryGetValue((ushort)insn.Operand, out ScriptSaveVariableUse? use) ? use : null;

        Insn older = default, previous = default;
        for (long at = codeStart; at < codeEnd;)
        {
            byte op = file[at];
            bool wide = (op & OperandBit) != 0;
            if (wide && at + WideSize > codeEnd) return null;
            var insn = new Insn((AtelOp)op, wide ? *(short*)(file + at + 1) : (short)0);
            at += wide ? WideSize : 1;

            if (Comparisons.TryGetValue(insn.Op, out string? comparison))
            {
                if (SaveVar(older) is { } left && Constant(previous) is int right) left.Compared.Add($"{comparison} {right}");
                else if (SaveVar(previous) is { } swapped && Constant(older) is int constant && Mirrored.TryGetValue(comparison, out string? mirrored))
                    swapped.Compared.Add($"{mirrored} {constant}");
            }
            else if (insn.Op is AtelOp.POPV or AtelOp.POPVL
                     && useByVarIndex.TryGetValue((ushort)insn.Operand, out ScriptSaveVariableUse? stored))
            {
                stored.Stored.Add(Constant(previous) is int value ? value.ToString() : "?");
            }

            older = previous;
            previous = insn;
        }
        return saveVars;
    }
}
