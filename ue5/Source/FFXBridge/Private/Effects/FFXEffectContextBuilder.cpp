#include "Effects/FFXEffectContextBuilder.h"

#include "ActorReplacement/FFXActorHub.h"
#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Effects/FFXModelPoint.h"
#include "Effects/FFXWeaponTrailPoints.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    constexpr uint16 NoWeapon         = 0xFFFF;
    constexpr uint8  NoKiller         = 0xFF;
    constexpr uint16 DamagesHp        = 1 << 0;
    constexpr uint16 DamagesMp        = 1 << 1;
    constexpr uint16 DamagesCtb       = 1 << 2;
    constexpr uint16 HalvedByShell    = 1 << 5;
    constexpr uint16 HalvedByProtect  = 1 << 6;
    constexpr uint16 Critical         = 1 << 8;

    EFFXHitOutcome Outcome(int8 Value)
    {
        if (Value >= static_cast<int8>(EFFXHitOutcome::Landed) && Value <= static_cast<int8>(EFFXHitOutcome::Immune)) return static_cast<EFFXHitOutcome>(Value);

        static bool bReported = false;
        if (!bReported)
        {
            bReported = true;
            UE_LOG(LogTemp, Error, TEXT("[effects] a hit record holds outcome %d, which FFX never writes; such hits read as landed."), Value);
        }
        return EFFXHitOutcome::Landed;
    }

    FFFXEffectCharacter Model(const FFFXBattleParticipant& Participant, const UFFXActorHub& Actors)
    {
        FFFXEffectCharacter Out;
        Out.bHasModel = Participant.bHasActor;
        if (Out.bHasModel)
        {
            Out.ActorSlot = Participant.ActorSlot;
            Out.Transform = UFFXActorHub::ToUnreal(Participant.RenderMatrix);
            for (const FVector& Point : Participant.Points) Out.Points.Add(FFXWorldTransform::PointMatrix().TransformPosition(Point));
            FFXPointSockets::PlaceAtSockets(Actors.GetReplacingActorsInSlot(Participant.ActorSlot), Out.Points);
            Out.Centre = Out.Points[static_cast<int32>(EFFXModelPoint::BattleEffect)];
        }
        return Out;
    }

    // Bot: The channel lists every character a live effect involves; one it does not is an error in the mod,
    // reported once per chr.
    FFFXEffectCharacter Character(int32 Chr, const TArray<FFFXBattleCharacterRecord>& Characters, const UFFXActorHub& Actors)
    {
        FFFXEffectCharacter Out;
        Out.Chr = Chr;
        if (!Characters.IsValidIndex(Chr) || !Characters[Chr].bInvolved)
        {
            static TSet<int32> Reported;
            if (!Reported.Contains(Chr))
            {
                Reported.Add(Chr);
                UE_LOG(LogTemp, Error, TEXT("[effects] the mod published an effect involving chr %d without that character; it has no model here."), Chr);
            }
            return Out;
        }

        const FFFXBattleCharacterRecord& Record = Characters[Chr];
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
        Out.bHasHome    = Record.bHasHome;
        if (Record.bHasHome) Out.HomePosition = FFXWorldTransform::PointMatrix().TransformPosition(Record.Home);
        Out.KilledBy    = Record.KilledBy == NoKiller ? INDEX_NONE : Record.KilledBy;
        Out.bOverkilled = Record.bOverkilled;
        return Out;
    }
}

FFFXEffectContext FFXEffectContextBuilder::BattleEffect(const FFFXBattleEffect& Effect, const TArray<FFFXBattleCharacterRecord>& Characters, const UFFXActorHub& Actors)
{
    FFFXEffectContext Context;
    Context.Family      = EFFXEffectFamily::BattleEffect;
    Context.Instance    = Effect.Instance;
    Context.bHasDrawnOn = true;
    Context.DrawnOn     = Character(Effect.DrawnOn, Characters, Actors);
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
        if (Context.DrawnOn.bHasModel) FFXWeaponTrailPoints::Find(Actors, Context.DrawnOn.ActorSlot, Context.BattleEffect.TrailStart, Context.BattleEffect.TrailEnd);
        Context.BattleEffect.TrailColour = FLinearColor(Effect.TrailColour.R / 128.f, Effect.TrailColour.G / 128.f, Effect.TrailColour.B / 128.f, Effect.TrailColour.A / 128.f);
    }
    return Context;
}

FFFXEffectHit FFXEffectContextBuilder::Hit(const FFFXEffectHitRecord& Record, const TArray<FFFXBattleCharacterRecord>& Characters, const UFFXActorHub& Actors)
{
    FFFXEffectHit Hit;
    Hit.Number      = static_cast<int32>(Record.Number);
    Hit.Target      = Character(Record.Target, Characters, Actors);
    Hit.Outcome          = Outcome(Record.Outcome);
    Hit.bCritical        = (Record.DamageMask & Critical) != 0;
    Hit.bHalvedByProtect = (Record.DamageMask & HalvedByProtect) != 0;
    Hit.bHalvedByShell   = (Record.DamageMask & HalvedByShell) != 0;
    Hit.bDamagesHp  = (Record.DamageMask & DamagesHp) != 0;
    Hit.bDamagesMp  = (Record.DamageMask & DamagesMp) != 0;
    Hit.bDamagesCtb = (Record.DamageMask & DamagesCtb) != 0;
    Hit.HpDamage    = Record.Hp;
    Hit.MpDamage    = Record.Mp;
    Hit.CtbDamage   = Record.Ctb;
    return Hit;
}

FFFXEffectContext FFXEffectContextBuilder::Spell(const FFFXSpellCast& Cast, const TArray<FFFXBattleCharacterRecord>& Characters, const UFFXActorHub& Actors)
{
    FFFXEffectContext Context;
    Context.Family       = EFFXEffectFamily::Spell;
    Context.Instance     = Cast.Counter;
    Context.bHasAttacker = true;
    Context.Attacker     = Character(Cast.Caster, Characters, Actors);
    for (const uint8 Target : Cast.Targets) Context.Targets.Add(Character(Target, Characters, Actors));
    Context.HitCount = static_cast<int32>(Cast.HitCount);

    Context.Spell.MagicId = Cast.MagicId;
    Context.Spell.Phase   = Cast.Phase;
    return Context;
}

FFFXEffectContext FFXEffectContextBuilder::FieldEffect(const FString& LevelName, const FFFXFieldEffectInstance& Instance, const UFFXActorHub& Actors)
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

    Context.bHasDrawnOn = Instance.bBoundToActor;
    if (Instance.bBoundToActor)
    {
        Context.DrawnOn = Model(Instance.BoundActor, Actors);
        Context.FieldEffect.BoundBone = Instance.BoundBone;
    }
    return Context;
}

FString FFXEffectContextBuilder::DescribeHit(const FFFXEffectHit& Hit)
{
    TArray<FString> Notes;
    if (Hit.Outcome != EFFXHitOutcome::Landed) Notes.Add(UEnum::GetDisplayValueAsText(Hit.Outcome).ToString().ToLower());
    if (Hit.bCritical) Notes.Add(TEXT("critical"));
    if (Hit.bHalvedByProtect) Notes.Add(TEXT("halved by protect"));
    if (Hit.bHalvedByShell) Notes.Add(TEXT("halved by shell"));
    Notes.Add(FString::Printf(TEXT("hp %d%s"), Hit.HpDamage, Hit.bDamagesHp ? TEXT("") : TEXT(" (unset)")));
    Notes.Add(FString::Printf(TEXT("mp %d%s"), Hit.MpDamage, Hit.bDamagesMp ? TEXT("") : TEXT(" (unset)")));
    Notes.Add(FString::Printf(TEXT("ctb %d%s"), Hit.CtbDamage, Hit.bDamagesCtb ? TEXT("") : TEXT(" (unset)")));
    return FString::Printf(TEXT("on chr %d: %s"), Hit.Target.Chr, *FString::Join(Notes, TEXT(", ")));
}

FTransform FFXModelPointTransform(const FFFXEffectCharacter& Character, EFFXModelPoint Point)
{
    FTransform Transform = Character.Transform;
    Transform.SetLocation(Character.Points[static_cast<int32>(Point)]);
    return Transform;
}
