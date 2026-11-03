using System.Collections.Generic;

using Fahrenheit.FFX;
using Fahrenheit.FFX.Battle;

namespace FfxUe5;

// Bot: The battle character's effect state byte while the loaded magic DLL plays; it returns to 0 once the
// DLL is unloaded.
internal enum SpellPhase : byte
{
    Start  = 4,
    Hit    = 5,
    Finish = 6,
}

// Bot: One cast in progress: the caster's Counter numbers its casts, so (Caster, Counter) is the instance.
internal sealed record SpellCast(int MagicId, SpellPhase Phase, int Counter, BattleParticipant Caster, List<BattleParticipant> Targets);

// Bot: Reads FFX's battle characters for casts the magic DLL is playing. Per character (stride 0xF90 from
// the battle chr base): +0xDFB the effect state (request 16, cast motion 2, waiting on load 3, then
// Start/Hit/Finish), +0xD40 the target chr ids, 0xFF-terminated, +0xE1C the cast counter. Only one magic DLL
// is loaded at a time, so a playing cast's magic id is the loaded one.
internal static unsafe class SpellCastReader
{
    private const int  StateOffset   = 0xDFB;
    private const int  TargetsOffset = 0xD40;
    private const int  CounterOffset = 0xE1C;
    private const byte EndOfTargets  = 0xFF;

    public static void ReadPlaying(List<SpellCast> casts)
    {
        casts.Clear();
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0) return;

        Chr* characters = Globals.Battle.player_characters;
        if (characters == null) return;

        for (int chr = 0; chr < BattleParticipantReader.ChrCount; chr++)
        {
            byte* character = (byte*)(characters + chr);
            if (!IsPlaying(character[StateOffset])) continue;

            casts.Add(new SpellCast(
                EffectOwnership.LoadedMagicId,
                (SpellPhase)character[StateOffset],
                *(int*)(character + CounterOffset),
                BattleParticipantReader.Read((byte)chr),
                TargetsOf(character)));
        }
    }

    private static bool IsPlaying(byte state) => state is (byte)SpellPhase.Start or (byte)SpellPhase.Hit or (byte)SpellPhase.Finish;

    private static List<BattleParticipant> TargetsOf(byte* caster)
    {
        var targets = new List<BattleParticipant>();
        for (int i = 0; i < BattleParticipantReader.ChrCount; i++)
        {
            byte target = caster[TargetsOffset + i];
            if (target == EndOfTargets) break;
            if (target < BattleParticipantReader.ChrCount) targets.Add(BattleParticipantReader.Read(target));
        }
        return targets;
    }
}
