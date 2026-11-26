#include "Effects/FFXEffectContextBuilder.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Effects/FFXModelPoint.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    constexpr uint16 NoWeapon      = 0xFFFF;
    constexpr uint16 DamagesHp     = 1 << 0;
    constexpr uint16 DamagesMp     = 1 << 1;
    constexpr uint16 DamagesCtb    = 1 << 2;

    FFFXEffectCharacter Model(const FFFXBattleParticipant& Participant, const UFFXActorHub& Actors)
    {
        FFFXEffectCharacter Out;
        Out.Chr = Participant.Chr;
        Out.bHasModel = Participant.bHasActor;
        if (Out.bHasModel)
        {
            Out.Transform = UFFXActorHub::ToUnreal(Participant.RenderMatrix);
            for (const FVector& Point : Participant.Points) Out.Points.Add(FFXWorldTransform::PointMatrix().TransformPosition(Point));
            FFXPointSockets::PlaceAtSockets(Actors.GetReplacingActorsInSlot(Participant.ActorSlot), Out.Points);
            Out.Centre = Out.Points[static_cast<int32>(EFFXModelPoint::BattleEffect)];
        }
        return Out;
    }

    // Bot: The channel lists every character a live effect involves; one it does not is an error in the mod,
    // reported once per chr.
    FFFXEffectCharacter Character(int32 Chr, const TArray<FFFXBattleEffectCharacter>& Characters, const UFFXActorHub& Actors)
    {
        FFFXEffectCharacter Out;
        Out.Chr = Chr;
        if (!Characters.IsValidIndex(Chr) || !Characters[Chr].bInvolved)
        {
            static TSet<int32> Reported;
            if (!Reported.Contains(Chr))
            {
                Reported.Add(Chr);
                UE_LOG(LogTemp, Error, TEXT("[battle-effects] the mod published an effect involving chr %d without that character; it has no model here."), Chr);
            }
            return Out;
        }

        const FFFXBattleEffectCharacter& Record = Characters[Chr];
        Out = Model(Record.Participant, Actors);
        Out.Chr = Chr;
        Out.bHasBody = true;
        if (Record.WeaponModel != NoWeapon)
        {
            Out.WeaponModel = Record.WeaponModel;
            Out.WeaponModelPath = FFXModelPath::Describe(Record.WeaponModel);
        }
        Out.WeaponElements = Record.WeaponElements;

        const float Length = FMath::Abs(FFXWorldTransform::PositionScale);
        Out.Height      = Record.Height * Length;
        Out.Width       = Record.Width * Length;
        Out.SizeScale   = Record.SizeScale;
        Out.bFlying     = Record.bFlying;
        Out.HoverHeight = static_cast<float>(FFXWorldTransform::FieldPointMatrix().TransformVector(FVector(0.0, Record.HoverHeight, 0.0)).Z);
        Out.Ground      = Record.Ground;
        return Out;
    }
}

FFFXEffectContext FFXEffectContextBuilder::BattleEffect(const FFFXBattleEffect& Effect, const TArray<FFFXBattleEffectCharacter>& Characters, const UFFXActorHub& Actors)
{
    FFFXEffectContext Context;
    Context.Family      = EFFXEffectFamily::BattleEffect;
    Context.Instance    = Effect.Instance;
    Context.bHasDrawnOn = true;
    Context.DrawnOn     = Character(Effect.Anchor.Chr, Characters, Actors);
    Context.bHasAttacker = Effect.Attacker != INDEX_NONE;
    if (Context.bHasAttacker) Context.Attacker = Character(Effect.Attacker, Characters, Actors);
    for (const uint8 Target : Effect.Targets) Context.Targets.Add(Character(Target, Characters, Actors));
    Context.HitCount = static_cast<int32>(Effect.HitCount);

    Context.BattleEffect.Source    = FFXBattleEffectKey::DescribeSource(Effect.Source);
    Context.BattleEffect.Role      = Effect.Role;
    Context.BattleEffect.EffNo     = Effect.EffNo;
    Context.BattleEffect.Copy      = Effect.Copy;
    Context.BattleEffect.CopyCount = Effect.CopyCount;

    Context.BattleEffect.bHasTrail = Effect.bHasTrail;
    if (Effect.bHasTrail)
    {
        Context.BattleEffect.TrailStart  = FFXWorldTransform::PointMatrix().TransformPosition(Effect.TrailStart);
        Context.BattleEffect.TrailEnd    = FFXWorldTransform::PointMatrix().TransformPosition(Effect.TrailEnd);
        Context.BattleEffect.TrailColour = FLinearColor(Effect.TrailColour.R / 128.f, Effect.TrailColour.G / 128.f, Effect.TrailColour.B / 128.f, Effect.TrailColour.A / 128.f);
    }
    return Context;
}

FFFXEffectHit FFXEffectContextBuilder::BattleEffectHit(const FFFXBattleEffectHitRecord& Record, const TArray<FFFXBattleEffectCharacter>& Characters, const UFFXActorHub& Actors)
{
    FFFXEffectHit Hit;
    Hit.Number      = static_cast<int32>(Record.Number);
    Hit.Target      = Character(Record.Target, Characters, Actors);
    Hit.Reaction    = Record.Reaction;
    Hit.Outcome     = Record.Outcome;
    Hit.bDamagesHp  = (Record.DamageMask & DamagesHp) != 0;
    Hit.bDamagesMp  = (Record.DamageMask & DamagesMp) != 0;
    Hit.bDamagesCtb = (Record.DamageMask & DamagesCtb) != 0;
    Hit.HpDamage    = Record.Hp;
    Hit.MpDamage    = Record.Mp;
    Hit.CtbDamage   = Record.Ctb;
    return Hit;
}

FFFXEffectContext FFXEffectContextBuilder::Spell(const FFFXSpellCast& Cast, const UFFXActorHub& Actors)
{
    FFFXEffectContext Context;
    Context.Family       = EFFXEffectFamily::Spell;
    Context.Instance     = Cast.Counter;
    Context.bHasAttacker = true;
    Context.Attacker     = Model(Cast.Caster, Actors);
    for (const FFFXBattleParticipant& Target : Cast.Targets) Context.Targets.Add(Model(Target, Actors));

    Context.Spell.MagicId = Cast.MagicId;
    Context.Spell.Phase   = Cast.Phase;
    return Context;
}

FFFXEffectContext FFXEffectContextBuilder::FieldEffect(const FString& LevelName, const FFFXFieldEffectInstance& Instance)
{
    static const FMatrix FieldToUnreal = FFXWorldTransform::FieldPointMatrix();
    static const FMatrix UnrealToField = FieldToUnreal.Inverse();

    FFFXEffectContext Context;
    Context.Family   = EFFXEffectFamily::FieldEffect;
    Context.Instance = Instance.Entry;

    Context.FieldEffect.Level         = LevelName;
    Context.FieldEffect.Entry         = Instance.Entry;
    Context.FieldEffect.RunState      = Instance.RunState;
    Context.FieldEffect.bHasTransform = Instance.bHasWorldMatrix;
    // Bot: Conjugated by the axis map, so its mirror cancels and the effect keeps FFX's own scale.
    if (Instance.bHasWorldMatrix) Context.FieldEffect.Transform = FTransform(UnrealToField * Instance.WorldMatrix * FieldToUnreal);
    return Context;
}

FTransform FFXModelPointTransform(const FFFXEffectCharacter& Character, EFFXModelPoint Point)
{
    FTransform Transform = Character.Transform;
    Transform.SetLocation(Character.Points[static_cast<int32>(Point)]);
    return Transform;
}
