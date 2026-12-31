using System;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX.Battle;

using FfxCall = Fahrenheit.FFX.FhCall;

namespace FfxUe5;

// Bot: Tells of each turn FFX gives and each command that begins. Game thread only.
internal sealed unsafe class BattleTurns
{
    // Bot: FUN_00799cd0, Doom's count, which FUN_00792a90 calls once as it gives a character the turn, doomed or not.
    private const nint CountDoomRva = 0x399CD0;

    private const int ChrCommand    = 0xF5C;
    private const int CueCommand    = 0x10;
    private const int CommandTargets = 0x10;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_CountDoom(int chr, nint character, nint cue, int serial);

    private readonly CachedCall<d_CountDoom> _countDoom = CachedCall<d_CountDoom>.InFfx(CountDoomRva);
    private readonly CachedCall<FfxCall.d_MsCalcCommand> _beginCommand = new(() => FfxCall.MsCalcCommand);

    public event Action<TurnRecord>? TurnGiven;
    public event Action<ActionRecord>? ActionBegan;

    public bool Install(FhModule owner) => _countDoom.Hook(owner, h_count_doom) & _beginCommand.Hook(owner, h_begin_command);

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private int h_count_doom(int chr, nint character, nint cue, int serial)
    {
        TurnGiven?.Invoke(new TurnRecord((byte)chr));
        return _countDoom.Next(chr, character, cue, serial);
    }

    // Bot: FUN_007892e0 settles what the command becomes and whom it reaches, and works out its hits.
    [UnmanagedCallConv(CallConvs = [ typeof(CallConvCdecl) ])]
    private void h_begin_command(AttackCue* cue, int index)
    {
        _beginCommand.Next(cue, index);

        Chr* characters = Fahrenheit.FFX.Globals.Battle.player_characters;
        if (cue == null || characters == null || index >= cue->command_count || cue->attacker_id >= BattleParticipantReader.ChrCount) return;

        int  command = *(ushort*)((byte*)(characters + cue->attacker_id) + ChrCommand);
        uint targets = *(uint*)((byte*)cue + index * CueCommand + CommandTargets);
        ActionBegan?.Invoke(new ActionRecord(cue->attacker_id, command, ChrMask.List(targets)));
    }
}
