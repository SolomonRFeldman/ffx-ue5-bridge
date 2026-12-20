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

// Bot: One cast in progress: the caster's Counter numbers its casts, so (Caster, Counter) is the instance. Targets are
// chr ids in FFX's order; Hits every hit FFX applied for the cast so far, oldest first.
internal sealed record SpellCast(int MagicId, SpellPhase Phase, int Counter, byte Caster, List<byte> Targets, IReadOnlyList<BattleEffectHit> Hits);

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

    // Bot: Lists the casts playing, with the characters they involve (caster, targets and every hit's target), and
    // forgets the hits of casts that ended.
    public static void ReadPlaying(List<SpellCast> casts, SpellCastHits hits, InvolvedCharacters characters)
    {
        casts.Clear();
        characters.Clear();
        if (Fahrenheit.FhCall.MsBattleCheck.fnptr!() == 0)
        {
            hits.KeepOnly(casts);
            return;
        }

        Chr* characterTable = Globals.Battle.player_characters;
        for (int chr = 0; characterTable != null && chr < BattleParticipantReader.ChrCount; chr++)
        {
            if (!TryGetPlaying((byte)chr, out int counter)) continue;

            byte* character = (byte*)(characterTable + chr);
            var cast = new SpellCast(EffectOwnership.LoadedMagicId, (SpellPhase)character[StateOffset], counter, (byte)chr, TargetsOf(character),
                                     hits.Of((byte)chr, counter));
            casts.Add(cast);

            characters.Involve(cast.Caster);
            foreach (byte target in cast.Targets) characters.Involve(target);
            foreach (BattleEffectHit hit in cast.Hits) characters.Involve(hit.Target);
        }
        hits.KeepOnly(casts);
    }

    // Bot: Whether chr is casting a spell the magic DLL plays, and that cast's counter.
    public static bool TryGetPlaying(byte chr, out int counter)
    {
        counter = 0;
        Chr* characters = Globals.Battle.player_characters;
        if (characters == null || chr >= BattleParticipantReader.ChrCount) return false;

        byte* character = (byte*)(characters + chr);
        if (!IsPlaying(character[StateOffset])) return false;

        counter = *(int*)(character + CounterOffset);
        return true;
    }

    private static bool IsPlaying(byte state) => state is (byte)SpellPhase.Start or (byte)SpellPhase.Hit or (byte)SpellPhase.Finish;

    private static List<byte> TargetsOf(byte* caster)
    {
        var targets = new List<byte>();
        for (int i = 0; i < BattleParticipantReader.ChrCount; i++)
        {
            byte target = caster[TargetsOffset + i];
            if (target == EndOfTargets) break;
            if (target < BattleParticipantReader.ChrCount) targets.Add(target);
        }
        return targets;
    }
}
