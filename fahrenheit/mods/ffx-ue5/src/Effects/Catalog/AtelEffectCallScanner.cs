using System.Collections.Generic;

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

// Bot: Reports the effect calls of an atel script chunk's code; a call's arguments are read as constants only when
// each was pushed by a PUSHII.
internal static unsafe class AtelEffectCallScanner
{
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
        List<AtelCallSite>? sites = AtelCallDecoder.Calls(file, length, chunkOffset);
        if (sites == null) return null;

        var calls = new List<AtelEffectCall>();
        foreach (AtelCallSite site in sites)
        {
            if (EffectCalls.TryGetValue(site.CallId, out var call)) calls.Add(new AtelEffectCall(call.Kind, site.CallId, site.LastArgs(call.Args)));
        }
        return calls;
    }
}
