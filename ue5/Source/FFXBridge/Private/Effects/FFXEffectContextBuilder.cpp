#include "Effects/FFXEffectContextBuilder.h"

#include "ActorReplacement/FFXModelPath.h"
#include "ActorReplacement/FFXPointSockets.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "Effects/FFXModelPoint.h"
#include "Effects/FFXWeaponTrailPoints.h"
#include "Engine/World.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXBattleEffect.h"
#include "GameState/FFXBattleRecords.h"
#include "GameState/FFXBattleSubsystem.h"
#include "GameState/FFXLevelEffect.h"
#include "SceneCapture/FFXWorldTransform.h"

namespace
{
    FFFXEffectCharacter Model(const FFFXBattleParticipant& Participant, const UFFXActorSubsystem& Actors)
    {
        if (!Participant.bHasActor) return FFFXEffectCharacter();

        FFFXEffectCharacter Out;
        Out.bHasModel = true;
        Out.ActorSlot = Participant.ActorSlot;
        Out.Transform = FFXModelBasis::ToWorld(Participant.RenderMatrix);
        for (const FVector& Point : Participant.Points) Out.Points.Add(FFXWorldTransform::PointMatrix().TransformPosition(Point));
        if (const UFFXActor* Actor = Actors.GetActorInSlot(Participant.ActorSlot)) FFXPointSockets::PlaceAtSockets(Actor->GetReplacements(), Out.Points);
        Out.Centre = Out.Points[static_cast<int32>(EFFXModelPoint::BattleEffect)];
        return Out;
    }

    // Bot: The mod sends every character a live effect involves; one it does not is an error in the mod, reported once each.
    FFFXEffectCharacter Involved(int32 Number, const UFFXBattleSubsystem& Battle)
    {
        FFFXEffectCharacter Out;
        if (Battle.TryGetEffectCharacter(Number, Out)) return Out;

        static TSet<int32> Reported;
        if (!Reported.Contains(Number))
        {
            Reported.Add(Number);
            UE_LOG(LogTemp, Error, TEXT("[effects] the mod sent an effect involving chr %d without that character; it has no model here."), Number);
        }
        Out.Chr = Number;
        return Out;
    }
}

FFFXEffectCharacter FFXEffectContextBuilder::Character(const FFFXEffectCharacterRecord& Record, const UFFXActorSubsystem& Actors)
{
    FFFXEffectCharacter Out = Model(Record.Participant, Actors);
    Out.Chr = Record.Participant.Chr;
    Out.bHasBody = true;
    if (Record.WeaponModel != INDEX_NONE)
    {
        Out.WeaponModel = Record.WeaponModel;
        Out.WeaponModelPath = FFXModelPath::Describe(static_cast<uint16>(Record.WeaponModel));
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
    Out.KilledBy    = Record.KilledBy;
    Out.bOverkilled = Record.bOverkilled;
    return Out;
}

FFFXEffectContext FFXEffectContextBuilder::BattleEffect(const UFFXBattleEffect& Playing, const UFFXBattleSubsystem& Battle)
{
    const FFFXBattleEffectRecord& Effect = Playing.GetRecord();
    FFFXEffectContext Context;
    Context.Family      = EFFXEffectFamily::BattleEffect;
    Context.Instance    = Effect.Instance;
    Context.bHasDrawnOn = true;
    Context.DrawnOn     = Involved(Effect.DrawnOn, Battle);
    Context.bHasAttacker = Effect.Attacker != INDEX_NONE;
    if (Context.bHasAttacker) Context.Attacker = Involved(Effect.Attacker, Battle);
    for (const int32 Target : Effect.Targets) Context.Targets.Add(Involved(Target, Battle));
    Context.HitCount = Effect.Hits.Num();

    Context.BattleEffect.Source    = Playing.GetSource();
    Context.BattleEffect.Role      = Effect.Role;
    Context.BattleEffect.EffNo     = Effect.EffNo;
    Context.BattleEffect.Copy      = Effect.Copy;
    Context.BattleEffect.CopyCount = Effect.CopyCount;

    Context.BattleEffect.bHasTrail = Playing.GetTrail(Context.BattleEffect.TrailStart, Context.BattleEffect.TrailEnd, Context.BattleEffect.TrailColour);
    if (Context.BattleEffect.bHasTrail && Context.DrawnOn.bHasModel)
    {
        const UFFXActorSubsystem& Actors = *Battle.GetWorld()->GetSubsystem<UFFXActorSubsystem>();
        FFXWeaponTrailPoints::Find(Actors, Context.DrawnOn.ActorSlot, Context.BattleEffect.TrailStart, Context.BattleEffect.TrailEnd);
    }
    return Context;
}

FFFXEffectHit FFXEffectContextBuilder::Hit(const FFFXHitRecord& Hit, const UFFXBattleSubsystem& Battle)
{
    FFFXEffectHit Out;
    Out.Target           = Involved(Hit.Target, Battle);
    Out.Outcome          = Hit.Outcome;
    Out.bCritical        = Hit.bCritical;
    Out.bHalvedByProtect = Hit.bHalvedByProtect;
    Out.bHalvedByShell   = Hit.bHalvedByShell;
    Out.bDamagesHp       = Hit.bDamagesHp;
    Out.bDamagesMp       = Hit.bDamagesMp;
    Out.bDamagesCtb      = Hit.bDamagesCtb;
    Out.HpDamage         = Hit.HpDamage;
    Out.MpDamage         = Hit.MpDamage;
    Out.CtbDamage        = Hit.CtbDamage;
    return Out;
}

FFFXEffectContext FFXEffectContextBuilder::Spell(const FFFXSpellCastRecord& Cast, const UFFXBattleSubsystem& Battle)
{
    FFFXEffectContext Context;
    Context.Family       = EFFXEffectFamily::Spell;
    Context.Instance     = Cast.Counter;
    Context.bHasAttacker = true;
    Context.Attacker     = Involved(Cast.Caster, Battle);
    for (const int32 Target : Cast.Targets) Context.Targets.Add(Involved(Target, Battle));
    Context.HitCount = Cast.Hits.Num();

    Context.Spell.MagicId = Cast.MagicId;
    Context.Spell.Phase   = Cast.Phase;
    return Context;
}

FFFXEffectContext FFXEffectContextBuilder::LevelEffect(UFFXLevelEffect& Effect)
{
    FFFXEffectContext Context;
    Context.Family      = EFFXEffectFamily::LevelEffect;
    Context.Instance    = Effect.GetEntry();
    Context.LevelEffect = &Effect;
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
