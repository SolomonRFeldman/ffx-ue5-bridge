using System.Collections.Generic;
using System.Linq;
using System.Numerics;

namespace FfxUe5;

// Bot: The channel ffx.battle.spells: every spell FFX is playing, with the characters they involve.
internal readonly record struct SpellCastsRecord(List<SpellCastRecord> Casts, List<EffectCharacterRecord> Characters)
{
    public static SpellCastsRecord Of(List<SpellCast> casts, InvolvedCharacters characters)
        => new([.. casts.Select(SpellCastRecord.Of)], EffectCharacterRecord.AllOf(characters));
}

// Bot: (Caster, Counter) names the cast: the counter numbers the caster's casts. Hits are all FFX applied for it, oldest first.
internal readonly record struct SpellCastRecord(int MagicId, SpellPhase Phase, int Caster, int Counter, int[] Targets, HitRecord[] Hits)
{
    public static SpellCastRecord Of(SpellCast cast)
        => new(cast.MagicId, cast.Phase, cast.Caster, cast.Counter, [.. cast.Targets.Select(chr => (int)chr)], [.. cast.Hits]);
}

// Bot: The channel ffx.battle.effects: every battle effect FFX is playing, with the characters they involve.
internal readonly record struct BattleEffectsRecord(List<BattleEffectRecord> Effects, List<EffectCharacterRecord> Characters)
{
    public static BattleEffectsRecord Of(List<BattleEffect> effects, InvolvedCharacters characters)
        => new([.. effects.Select(BattleEffectRecord.Of)], EffectCharacterRecord.AllOf(characters));
}

// Bot: One effect on the one character it is drawn on, which Instance names while it plays. Source, Role and EffNo are its
// BattleEffectKey. Attacker is NoChr for none. The trail's points are in render space, its colour's bytes R, G, B, A.
internal readonly record struct BattleEffectRecord(
    int Instance, int Source, BattleEffectRole Role, int EffNo,
    int DrawnOn, int Copy, int CopyCount, int Attacker, int[] Targets, HitRecord[] Hits,
    bool HasTrail, Vector3 TrailStart, Vector3 TrailEnd, uint TrailColour)
{
    public static BattleEffectRecord Of(BattleEffect effect)
    {
        BattleEffectTrail trail = effect.Trail ?? default;
        return new BattleEffectRecord(
            effect.Instance, effect.Key.Source, effect.Key.Role, effect.Key.EffNo,
            effect.DrawnOn, effect.Copy, effect.CopyCount, effect.Owner.Attacker ?? BattleRecord.NoChr,
            [.. effect.Owner.Targets.Select(chr => (int)chr)], [.. effect.Hits],
            effect.Trail.HasValue, trail.Start, trail.End, trail.Colour);
    }
}

// Bot: A BattleCharacter as an effect's stand-in needs it, in FFX's units and render space. KilledBy is NoChr while it lives.
internal readonly record struct EffectCharacterRecord(
    ParticipantRecord Participant, int WeaponModel, byte WeaponElements,
    float Height, float Width, float SizeScale, bool Flying, float HoverHeight, int Ground,
    bool HasHome, Vector3 Home, int KilledBy, bool Overkilled)
{
    private const int NoWeapon = -1;

    public static List<EffectCharacterRecord> AllOf(InvolvedCharacters characters) => [.. characters.All.Select(Of)];

    private static EffectCharacterRecord Of(BattleCharacter character)
    {
        BattleCharacterBody body = character.Body;
        return new EffectCharacterRecord(
            ParticipantRecord.Of(character.Participant),
            character.WeaponModel == BattleCharacter.NoWeapon ? NoWeapon : character.WeaponModel,
            (byte)character.WeaponElements,
            body.Height, body.Width, body.SizeScale, body.Flying, body.HoverHeight, body.Ground,
            character.Home.Known, character.Home.Position,
            character.Death.KilledBy ?? BattleRecord.NoChr, character.Death.Overkilled);
    }
}

// Bot: Points are the model's, by number, in render space; none without an actor.
internal readonly record struct ParticipantRecord(int Chr, bool HasActor, int ActorSlot, RowMatrix RenderMatrix, Vector3[] Points)
{
    public static ParticipantRecord Of(BattleParticipant participant)
        => new(participant.Chr, participant.HasActor, participant.ActorSlot, RowMatrix.From(participant.RenderMatrix), participant.Points ?? []);
}
