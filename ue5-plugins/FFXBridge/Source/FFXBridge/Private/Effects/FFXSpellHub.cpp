#include "Effects/FFXSpellHub.h"

#include "ActorReplacement/FFXActorHub.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "Replacement/FFXReplacementMap.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSpellHub)

namespace
{
    TAutoConsoleVariable<bool> CVarShowSpellPoints(
        TEXT("ffx.Spells.ShowPoints"), false,
        TEXT("Draws and names FFX's model points on the caster and targets of every spell while it plays, and logs each cast once with its magic id."));

    bool HasReached(EFFXSpellPhase Phase, EFFXSpellStartAt StartAt)
    {
        return StartAt == EFFXSpellStartAt::CastStart || Phase != EFFXSpellPhase::Start;
    }
}

bool UFFXSpellHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UFFXSpellHub::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFFXSpellHub, STATGROUP_Tickables);
}

void UFFXSpellHub::Deinitialize()
{
    for (const TPair<FFFXSpellStandInKey, TArray<FFXEffectStandIn>>& Spawned : StandIns)
    {
        for (const FFXEffectStandIn& StandIn : Spawned.Value) StandIn.DestroyNow();
    }
    StandIns.Reset();
    Super::Deinitialize();
}

void UFFXSpellHub::Tick(float DeltaTime)
{
    RefreshRules();
    if (!Channel.TryRead(Casts)) return;

    TSet<FFFXSpellStandInKey> Present;
    for (const FFFXSpellCast& Cast : Casts)
    {
        if (CVarShowSpellPoints.GetValueOnGameThread())
        {
            DrawPoints(Cast);
            DescribeOnce(Cast);
        }

        const auto IsCaster = [&Cast](const FFFXSpellParticipant& Target) { return Target.Chr == Cast.Caster.Chr; };
        Follow(Cast, Cast.Caster, true, Cast.Targets.ContainsByPredicate(IsCaster), Present);
        for (const FFFXSpellParticipant& Target : Cast.Targets)
        {
            if (!IsCaster(Target)) Follow(Cast, Target, false, true, Present);
        }
    }
    RetireAbsent(Present);
}

void UFFXSpellHub::Follow(const FFFXSpellCast& Cast, const FFFXSpellParticipant& PlacedOn, bool bCaster, bool bTarget, TSet<FFFXSpellStandInKey>& Present)
{
    const FFFXSpellStandInKey Key{ Cast.Caster.Chr, Cast.Counter, PlacedOn.Chr };
    Present.Add(Key);

    TArray<const FFFXSpellStandInRule*, TInlineAllocator<2>> Placed;
    for (const FFFXSpellStandInRule& Rule : Rules.Find(Cast.MagicId))
    {
        const bool bPlacedHere = Rule.PlaceOn == EFFXSpellPlaceOn::Caster ? bCaster : bTarget;
        if (bPlacedHere && HasReached(Cast.Phase, Rule.StartAt) && PlacedOn.bHasActor) Placed.Add(&Rule);
    }

    TArray<FFXEffectStandIn>* Shown = StandIns.Find(Key);
    if (Placed.IsEmpty())
    {
        if (!Shown) return;
        for (const FFXEffectStandIn& StandIn : *Shown) Retire(Key, StandIn);
        StandIns.Remove(Key);
        return;
    }

    if (!Shown) Shown = &StandIns.Add(Key);
    for (int32 Index = 0; Index < Placed.Num(); ++Index)
    {
        const FFFXSpellStandInRule& Rule = *Placed[Index];
        const FTransform Transform = PlaceOn(PlacedOn, Rule.Anchor);
        if (Shown->IsValidIndex(Index) && (*Shown)[Index].IsSpawnedFrom(Rule.Source))
        {
            (*Shown)[Index].Place(Transform);
            continue;
        }

        FFXEffectStandIn Spawned = FFXEffectStandIn::Spawn(*GetWorld(), Rule.Source, Transform);
        if (Spawned.HoldsAnything())
        {
            UE_LOG(LogTemp, Log, TEXT("[spells] spawned '%s' on chr %u (%s) at %s for magic %d cast by chr %u"),
                   *Spawned.GetName(), Key.PlacedOn, *UEnum::GetDisplayValueAsText(Rule.PlaceOn).ToString(),
                   *UEnum::GetDisplayValueAsText(Rule.Anchor).ToString(), Cast.MagicId, Key.Caster);
        }
        if (!Shown->IsValidIndex(Index))
        {
            Shown->Add(MoveTemp(Spawned));
            continue;
        }
        Retire(Key, (*Shown)[Index]);
        (*Shown)[Index] = MoveTemp(Spawned);
    }
    for (int32 Index = Placed.Num(); Index < Shown->Num(); ++Index) Retire(Key, (*Shown)[Index]);
    Shown->RemoveAt(Placed.Num(), Shown->Num() - Placed.Num());
}

FTransform UFFXSpellHub::PlaceOn(const FFFXSpellParticipant& Participant, EFFXModelPoint Anchor)
{
    ReportUnmappedReplacement(Participant, Anchor);

    FTransform Transform = UFFXActorHub::ToUnreal(Participant.RenderMatrix);
    Transform.SetLocation(FFXWorldTransform::PointMatrix().TransformPosition(Participant.Points[static_cast<int32>(Anchor)]));
    return Transform;
}

void UFFXSpellHub::ReportUnmappedReplacement(const FFFXSpellParticipant& Participant, EFFXModelPoint Anchor)
{
    const UFFXActorHub* Actors = GetWorld()->GetSubsystem<UFFXActorHub>();
    if (!Actors || !Actors->IsReplaced(Participant.ActorSlot) || ReportedUnmapped.Contains(Participant.ActorSlot)) return;

    ReportedUnmapped.Add(Participant.ActorSlot);
    UE_LOG(LogTemp, Error, TEXT("[spells] chr %u is shown by a UE5 actor, and UE5 actors have no model point mapping yet; its "
                                "stand-in sits at FFX's %s, placed for FFX's model."),
           Participant.Chr, *UEnum::GetDisplayValueAsText(Anchor).ToString());
}

void UFFXSpellHub::DrawPoints(const FFFXSpellCast& Cast) const
{
    const auto Draw = [this](const FFFXSpellParticipant& Participant, const FColor& Colour)
    {
        if (!Participant.bHasActor) return;
        for (int32 Point = 0; Point < FFXModelPoints::Count; ++Point)
        {
            const FVector Location = FFXWorldTransform::PointMatrix().TransformPosition(Participant.Points[Point]);
            DrawDebugSphere(GetWorld(), Location, 4.0f, 6, Colour, false, -1.0f, SDPG_Foreground);
            DrawDebugString(GetWorld(), Location, UEnum::GetDisplayValueAsText(static_cast<EFFXModelPoint>(Point)).ToString(),
                            nullptr, Colour, 0.0f, true, 1.0f);
        }
    };

    Draw(Cast.Caster, FColor::Cyan);
    for (const FFFXSpellParticipant& Target : Cast.Targets) Draw(Target, FColor::Yellow);
}

void UFFXSpellHub::DescribeOnce(const FFFXSpellCast& Cast)
{
    const TPair<uint8, int32> Instance(Cast.Caster.Chr, Cast.Counter);
    if (Described.Contains(Instance)) return;
    Described.Add(Instance);

    const auto Describe = [](const FFFXSpellParticipant& Participant)
    {
        if (!Participant.bHasActor) return FString::Printf(TEXT("chr %u (no model)"), Participant.Chr);
        const bool bOwnCentre = !Participant.Points[static_cast<int32>(EFFXModelPoint::EffectCentre)]
                                    .Equals(Participant.Points[static_cast<int32>(EFFXModelPoint::Root)]);
        return FString::Printf(TEXT("chr %u (%s)"), Participant.Chr, bOwnCentre ? TEXT("own Effect Centre") : TEXT("Effect Centre falls back to Root"));
    };

    TArray<FString> Targets;
    for (const FFFXSpellParticipant& Target : Cast.Targets) Targets.Add(Describe(Target));
    UE_LOG(LogTemp, Log, TEXT("[spells] magic %d%s cast by %s on %s"), Cast.MagicId,
           Rules.Find(Cast.MagicId).IsEmpty() ? TEXT("") : TEXT(" (replaced)"), *Describe(Cast.Caster), *FString::Join(Targets, TEXT(", ")));
}

void UFFXSpellHub::RetireAbsent(const TSet<FFFXSpellStandInKey>& Present)
{
    for (auto It = StandIns.CreateIterator(); It; ++It)
    {
        if (Present.Contains(It->Key)) continue;
        for (const FFXEffectStandIn& StandIn : It->Value) Retire(It->Key, StandIn);
        It.RemoveCurrent();
    }
}

void UFFXSpellHub::Retire(const FFFXSpellStandInKey& Key, const FFXEffectStandIn& StandIn)
{
    if (StandIn.HoldsAnything())
    {
        UE_LOG(LogTemp, Log, TEXT("[spells] retired '%s' from chr %u"), *StandIn.GetName(), Key.PlacedOn);
    }
    StandIn.Retire();
}

void UFFXSpellHub::RefreshRules()
{
    UFFXReplacementSubsystem* Replacements = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>();
    if (Replacements->GetRevision() == IndexedRevision) return;

    IndexedRevision = Replacements->GetRevision();
    Rules.Reset();

    const UFFXReplacementMap* Map = Replacements->GetMap();
    if (!Map) return;

    for (const FFFXSpellReplacement& Rule : Map->SpellReplacements)
    {
        // Bot: UFFXReplacementSubsystem::Publish reports a missing magic id.
        if (!Rule.bEnabled || Rule.MagicId <= 0) continue;

        Rules.Add(Rule.MagicId, FString::Printf(TEXT("magic %d"), Rule.MagicId),
                  FFFXSpellStandInRule{ { Rule.Name, Rule.Niagara, Rule.ReplacedBy }, Rule.PlaceOn, Rule.StartAt, Rule.Anchor }, TEXT("[spells]"));
    }
}
