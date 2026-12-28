#include "GameState/FFXBattleSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Effects/FFXEffectContextBuilder.h"
#include "Effects/FFXEffectRegistry.h"
#include "Engine/World.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXBattleHappenings.h"
#include "GameState/FFXBattleViews.h"
#include "GameState/FFXSessionSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXBattleSubsystem)

namespace
{
    constexpr int32 LastMember = 7;

    bool IsMember(int32 Number) { return Number >= 0 && Number <= LastMember; }

    bool IsBattle(EFFXBattlePhase Phase)
    {
        return Phase == EFFXBattlePhase::Starting || Phase == EFFXBattlePhase::Fighting || Phase == EFFXBattlePhase::Ending;
    }

    bool IsUndecided(EFFXBattlePhase Phase) { return Phase == EFFXBattlePhase::Starting || Phase == EFFXBattlePhase::Fighting; }

    const FFFXCombatant* FindIn(const TArray<FFFXCombatant>& Combatants, int32 Number)
    {
        return Combatants.FindByPredicate([Number](const FFFXCombatant& Each) { return Each.Number == Number; });
    }

    template <typename T>
    bool TryCopy(const T* Found, T& Out)
    {
        if (Found) Out = *Found;
        return Found != nullptr;
    }
}

void UFFXBattleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    StandIns = Collection.InitializeDependency<UFFXEffectRegistry>();
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Views = MakePimpl<FFFXBattleViews>(Channels, *Collection.InitializeDependency<UFFXTableReader>());
    Happenings = MakePimpl<FFFXBattleHappenings>(Channels, *this);

    StandIns->OnStandInAppeared.AddWeakLambda(this, [this](AActor& StandIn, EFFXEffectFamily Family)
    {
        if (Family != EFFXEffectFamily::LevelEffect) OnStandInAppeared.Broadcast(&StandIn);
    });
    StandIns->OnStandInLeft.AddWeakLambda(this, [this](AActor& StandIn, EFFXEffectFamily Family)
    {
        if (Family != EFFXEffectFamily::LevelEffect) OnStandInLeft.Broadcast(&StandIn);
    });
}

EFFXBattlePhase UFFXBattleSubsystem::GetPhase() const { return Views->Battle.Get().Phase; }
bool UFFXBattleSubsystem::IsInBattle() const { return IsBattle(GetPhase()); }
const FString& UFFXBattleSubsystem::GetEncounter() const { return Views->Battle.Get().Encounter; }
EFFXAmbush UFFXBattleSubsystem::GetAmbush() const { return Views->Battle.Get().Ambush; }
bool UFFXBattleSubsystem::IsUnderwater() const { return Views->Battle.Get().bUnderwater; }
const TArray<FFFXCombatant>& UFFXBattleSubsystem::GetCombatants() const { return Views->Combatants.Get(); }
int32 UFFXBattleSubsystem::GetTurnOf() const { return Views->Battle.Get().TurnOf; }
const TArray<int32>& UFFXBattleSubsystem::GetTurnOrder() const { return Views->Battle.Get().TurnOrder; }
int32 UFFXBattleSubsystem::GetChooser() const { return Views->Choice.Get().Chooser; }
const TArray<FFFXCommand>& UFFXBattleSubsystem::GetCommands() const { return Views->Choice.Get().Commands; }
const TArray<int32>& UFFXBattleSubsystem::GetTargets() const { return Views->Choice.Get().Targets; }
const FFFXBattleRewards& UFFXBattleSubsystem::GetRewards() const { return Views->Rewards.Get(); }
const TArray<FFFXSpellCast>& UFFXBattleSubsystem::GetSpells() const { return Views->Spells.Get().Casts; }
const TArray<FFFXBattleEffect>& UFFXBattleSubsystem::GetEffects() const { return Views->Effects.Get().Playing; }

const FFFXCombatant* UFFXBattleSubsystem::Find(int32 Number) const { return FindIn(GetCombatants(), Number); }
const UFFXActorSubsystem& UFFXBattleSubsystem::Actors() const { return *GetWorld()->GetSubsystem<UFFXActorSubsystem>(); }

bool UFFXBattleSubsystem::GetCombatant(int32 Number, FFFXCombatant& Combatant) const { return TryCopy(Find(Number), Combatant); }

bool UFFXBattleSubsystem::GetCombatantOf(const AActor* StandIn, FFFXCombatant& Combatant) const
{
    const int32 Slot = StandIn ? FFXActorEvents::SlotHeardBy(Actors(), *StandIn) : INDEX_NONE;
    if (Slot == INDEX_NONE) return false;
    return TryCopy(GetCombatants().FindByPredicate([Slot](const FFFXCombatant& Each) { return Each.ActorSlot == Slot; }), Combatant);
}

bool UFFXBattleSubsystem::GetSpellOf(const AActor* StandIn, FFFXSpellCast& Spell) const
{
    const FFFXEffectState* State = StandIns->GetBoundState(StandIn);
    if (!State || State->Context.Family != EFFXEffectFamily::Spell) return false;
    return TryCopy(GetSpells().FindByPredicate([&](const FFFXSpellCast& Each)
    {
        return Each.Caster == State->Context.Attacker.Chr && Each.CastNumber == State->Context.Instance;
    }), Spell);
}

bool UFFXBattleSubsystem::GetEffectOf(const AActor* StandIn, FFFXBattleEffect& Effect) const
{
    const FFFXEffectState* State = StandIns->GetBoundState(StandIn);
    if (!State || State->Context.Family != EFFXEffectFamily::BattleEffect) return false;
    return TryCopy(GetEffects().FindByPredicate([&](const FFFXBattleEffect& Each) { return Each.Instance == State->Context.Instance; }), Effect);
}

TArray<AActor*> UFFXBattleSubsystem::GetSpellStandIns(const FFFXSpellCast& Spell, bool bAdded) const
{
    for (const FFFXEffectHandle& Playing : StandIns->GetSpells(Spell.MagicId))
    {
        const FFFXEffectContext& Context = StandIns->GetState(Playing)->Context;
        if (Context.Attacker.Chr == Spell.Caster && Context.Instance == Spell.CastNumber) return StandIns->GetStandIns(Playing, bAdded ? EFFXStandInRole::Adds : EFFXStandInRole::Replaces);
    }
    return {};
}

TArray<AActor*> UFFXBattleSubsystem::GetEffectStandIns(const FFFXBattleEffect& Effect, bool bAdded) const
{
    for (const FFFXEffectHandle& Playing : StandIns->GetBattleEffects(Effect.Source, Effect.EffNo))
    {
        if (StandIns->GetState(Playing)->Context.Instance == Effect.Instance) return StandIns->GetStandIns(Playing, bAdded ? EFFXStandInRole::Adds : EFFXStandInRole::Replaces);
    }
    return {};
}

bool UFFXBattleSubsystem::TryGetEffectCharacter(int32 Number, FFFXEffectCharacter& Character) const
{
    const FFFXEffectCharacterRecord* Record = Views->FindEffectCharacter(Number);
    if (Record) Character = FFXEffectContextBuilder::Character(*Record, Actors());
    return Record != nullptr;
}

FFFXHeardHit::FHeard& UFFXBattleSubsystem::OnHit(const AActor* StandIn) { return HitHeard.For(*StandIn); }
FFFXHeardCombatant::FHeard& UFFXBattleSubsystem::OnTurnStarted(const AActor* StandIn) { return TurnHeard.For(*StandIn); }
FFFXHeardHp::FHeard& UFFXBattleSubsystem::OnHpChanged(const AActor* StandIn) { return HpHeard.For(*StandIn); }
FFFXHeardCombatant::FHeard& UFFXBattleSubsystem::OnDefeated(const AActor* StandIn) { return DefeatHeard.For(*StandIn); }

void UFFXBattleSubsystem::RaiseEvents()
{
    const FFFXBattleHappenings Happened = Happenings->Take();
    const FTold Before = MoveTemp(Told);
    const FTold Now = { GetPhase(), Views->Battle.Get().FrontLine, GetCombatants(), Session->GetGamesStarted() };
    Told = Now;

    // Bot: A game that starts is the session's to tell of, alone.
    if (Now.GamesStarted != Before.GamesStarted || Session->IsGameStarting()) return;

    RaiseStart(Before, Now);
    RaiseSwaps(Before, Now);
    RaiseHappenings(Happened);
    RaiseChanges(Before, Now);
    RaiseEnd(Before, Now);
}

void UFFXBattleSubsystem::RaiseStart(const FTold& Before, const FTold& Now)
{
    if (Now.Phase == EFFXBattlePhase::Fighting && Before.Phase != EFFXBattlePhase::Fighting) OnStarted.Broadcast();
}

void UFFXBattleSubsystem::RaiseSwaps(const FTold& Before, const FTold& Now)
{
    if (Now.Phase != EFFXBattlePhase::Fighting || Before.Phase != EFFXBattlePhase::Fighting) return;

    for (int32 Place = 0; Place < FMath::Min(Before.FrontLine.Num(), Now.FrontLine.Num()); ++Place)
    {
        const int32 Left = Before.FrontLine[Place], Joined = Now.FrontLine[Place];
        if (Left == Joined || !IsMember(Left) || !IsMember(Joined) || Now.FrontLine.Contains(Left) || Before.FrontLine.Contains(Joined)) continue;
        OnMemberSwapped.Broadcast(Left, Joined);
    }
}

void UFFXBattleSubsystem::RaiseHappenings(const FFFXBattleHappenings& Happened)
{
    const UFFXTableReader& Tables = *GetWorld()->GetSubsystem<UFFXTableReader>();
    for (const FFFXTurnRecord& Turn : Happened.Turns)
    {
        FFFXCombatant Combatant;
        if (!GetCombatant(Turn.Chr, Combatant)) continue;
        OnAnyTurnStarted.Broadcast(Combatant);
        TurnHeard.Broadcast(Actors(), Combatant.ActorSlot, Combatant);
    }
    for (const FFFXActionRecord& Action : Happened.Actions) OnActionStarted.Broadcast(FFXBattleRecords::ToAction(Action, Tables));
    for (const FFFXHitRecord& Record : Happened.Hits)
    {
        const FFFXHit Hit = FFXBattleRecords::ToHit(Record, Tables);
        const FFFXCombatant* Target = Find(Hit.Target);
        const int32 TargetSlot = Target ? Target->ActorSlot : INDEX_NONE;
        OnAnyHit.Broadcast(Hit);
        HitHeard.Broadcast(Actors(), TargetSlot, Hit);
    }
}

void UFFXBattleSubsystem::RaiseChanges(const FTold& Before, const FTold& Now)
{
    // Bot: FFX fills everyone in as the battle sets off, which is no change to tell of.
    if (!IsBattle(Now.Phase) || Before.Phase == EFFXBattlePhase::None || Before.Phase == EFFXBattlePhase::Starting) return;

    for (const FFFXCombatant& Combatant : Now.Combatants)
    {
        const FFFXCombatant* Was = FindIn(Before.Combatants, Combatant.Number);
        if (Was && *Was == Combatant) continue;

        OnCombatantChanged.Broadcast(Combatant);
        if (!Was) continue;

        if (Was->Hp != Combatant.Hp)
        {
            OnAnyHpChanged.Broadcast(Combatant, Was->Hp);
            HpHeard.Broadcast(Actors(), Combatant.ActorSlot, Combatant, Was->Hp);
        }
        if (Combatant.bDefeated && !Was->bDefeated)
        {
            OnAnyDefeated.Broadcast(Combatant);
            DefeatHeard.Broadcast(Actors(), Combatant.ActorSlot, Combatant);
        }
    }
}

void UFFXBattleSubsystem::RaiseEnd(const FTold& Before, const FTold& Now)
{
    if (IsUndecided(Before.Phase) && !IsUndecided(Now.Phase)) OnEnded.Broadcast(Views->Battle.Get().Result);
    if (Now.Phase == EFFXBattlePhase::Results && Before.Phase != EFFXBattlePhase::Results) OnRewards.Broadcast(GetRewards());
}

FString UFFXBattleSubsystem::Describe() const
{
    TArray<FString> Lines = { FFXStateText::Of(Views->Battle.Get()) };
    for (const FFFXCombatant& Combatant : GetCombatants()) Lines.Add(FFXStateText::Of(Combatant));
    if (GetChooser() != INDEX_NONE)
    {
        const auto Names = [](const TArray<FFFXCommand>& Commands) { return FString::JoinBy(Commands, TEXT(", "), [](const FFFXCommand& Each) { return Each.Name; }); };
        const FString Targets = FString::JoinBy(GetTargets(), TEXT(", "), [](int32 Each) { return FString::FromInt(Each); });
        Lines.Add(FString::Printf(TEXT("%d chooses from [%s], targets [%s]"), GetChooser(), *Names(GetCommands()), *Targets));
    }
    for (const FFFXSpellCast& Spell : GetSpells()) Lines.Add(TEXT("spell ") + FFXStateText::Of(Spell));
    for (const FFFXBattleEffect& Effect : GetEffects()) Lines.Add(TEXT("effect ") + FFXStateText::Of(Effect));
    Lines.Add(TEXT("rewards ") + FFXStateText::Of(GetRewards()));
    return FString::Join(Lines, TEXT("\n"));
}
