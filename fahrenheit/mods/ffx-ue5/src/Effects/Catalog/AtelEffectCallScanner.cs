using System.Collections.Generic;

using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: An atel call that plays a battle effect, sets an effect property or uses a command, with its arguments in
// call order (null where the script computes one instead of pushing a constant).
internal sealed record AtelEffectCall(AtelEffectCallKind Kind, ushort CallId, int?[] Args);

internal enum AtelEffectCallKind
{
    // Bot: Plays an effect of the caller's own effect data: args [0 in every script, effNo].
    OwnEffect,
    // Bot: Plays an effect of another character's own effect data: args [target, group, effNo] (FUN_007a4a90,
    // FUN_007a4f20; the target resolves through FUN_00794330).
    TargetEffect,
    // Bot: Plays a battle common effect: args [target, ?, effNo].
    CommonEffect,
    // Bot: Sets a battle character property: args [target, propertyId, value].
    SetProperty,
    // Bot: The caller uses a command: args [target, commandId]. 0x700B, 0x705A and 0x7117 queue it through
    // FUN_007ac9c0, each targeting differently; 0x7037 adds it to each target's up to four commands (FUN_007ac840).
    UseCommand,
}

// Bot: Decodes an atel script chunk's code in order and reports its effect calls. An instruction is an opcode
// byte with a 16-bit operand when bit 7 is set; a call's arguments are the instructions just before it, read as
// constants only when each is a PUSHII.
internal static unsafe class AtelEffectCallScanner
{
    private const byte OpPushII   = 0xAE;
    private const byte OpCall     = 0xB5;
    private const byte OpCallPopA = 0xD8;
    private const byte OperandBit = 0x80;
    private const int  WideSize   = 3;

    // Bot: Call ids seen playing effects or using commands in battle scripts, and their argument counts.
    private static readonly Dictionary<ushort, (AtelEffectCallKind Kind, int Args)> EffectCalls = new()
    {
        [0x7017] = (AtelEffectCallKind.OwnEffect, 2),
        [0x7062] = (AtelEffectCallKind.OwnEffect, 2),
        [0x7082] = (AtelEffectCallKind.OwnEffect, 2),
        [0x70D3] = (AtelEffectCallKind.TargetEffect, 3),
        [0x70D4] = (AtelEffectCallKind.TargetEffect, 3),
        [0x70E5] = (AtelEffectCallKind.CommonEffect, 3),
        [0x70E6] = (AtelEffectCallKind.CommonEffect, 3),
        [0x7018] = (AtelEffectCallKind.SetProperty, 3),
        [0x70AB] = (AtelEffectCallKind.SetProperty, 3),
        [0x700B] = (AtelEffectCallKind.UseCommand, 2),
        [0x705A] = (AtelEffectCallKind.UseCommand, 2),
        [0x7117] = (AtelEffectCallKind.UseCommand, 2),
        [0x7037] = (AtelEffectCallKind.UseCommand, 2),
    };

    // Bot: Null when the chunk's code does not fit in the file.
    public static List<AtelEffectCall>? Scan(byte* file, int length, int chunkOffset)
    {
        if (chunkOffset < 0 || chunkOffset + sizeof(AtelScriptChunk) > length) return null;

        AtelScriptChunk* chunk = (AtelScriptChunk*)(file + chunkOffset);
        long codeStart = chunkOffset + (long)chunk->offset_code;
        long codeEnd   = codeStart + chunk->code_length;
        if (codeEnd > length) return null;

        var calls = new List<AtelEffectCall>();
        var recent = new List<int?>();
        for (long at = codeStart; at < codeEnd;)
        {
            byte op = file[at];
            bool wide = (op & OperandBit) != 0;
            if (wide && at + WideSize > codeEnd) return null;
            short operand = wide ? *(short*)(file + at + 1) : (short)0;

            if (op is OpCall or OpCallPopA)
            {
                if (EffectCalls.TryGetValue((ushort)operand, out var call)) calls.Add(new AtelEffectCall(call.Kind, (ushort)operand, LastArgs(recent, call.Args)));
                recent.Clear();
            }
            else
            {
                recent.Add(op == OpPushII ? operand : null);
            }
            at += wide ? WideSize : 1;
        }
        return calls;
    }

    private static int?[] LastArgs(List<int?> recent, int count)
    {
        var args = new int?[count];
        int first = recent.Count - count;
        for (int i = 0; i < count; i++) args[i] = first + i >= 0 ? recent[first + i] : null;
        return args;
    }
}
