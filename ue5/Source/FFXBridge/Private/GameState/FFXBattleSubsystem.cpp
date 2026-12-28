#include "GameState/FFXBattleSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "Effects/FFXEffectContextBuilder.h"
#include "Effects/FFXEffectRegistry.h"
#include "Engine/World.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXBattleEffect.h"
#include "GameState/FFXBattleHappenings.h"
#include "GameState/FFXBattleObjects.h"
#include "GameState/FFXBattleViews.h"
#include "GameState/FFXCombatant.h"
#include "GameState/FFXSessionSubsystem.h"
#include "GameState/FFXSpellCast.h"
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
}

struct UFFXBattleSubsystem::FTold
{
    EFFXBattlePhase Phase = EFFXBattlePhase::None;
    TArray<int32> FrontLine;
    TMap<TWeakObjectPtr<UFFXCombatant>, FFFXCombatantRecord> Combatants;
    uint32 GamesStarted = 0;
};

void UFFXBattleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    StandIns = Collection.InitializeDependency<UFFXEffectRegistry>();
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    const UFFXTableReader& Tables = *Collection.InitializeDependency<UFFXTableReader>();
    Views = MakePimpl<FFFXBattleViews>(Channels, Tables);
    Objects = NewObject<UFFXBattleObjects>(this);
    Objects->Open(*Views, Tables);
    Told = MakePimpl<FTold>();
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
const TArray<FFFXCommand>& UFFXBattleSubsystem::GetCommands() const { return Views->Choice.Get().Commands; }
const FFFXBattleRewards& UFFXBattleSubsystem::GetRewards() const { return Views->Rewards.Get(); }
TArray<UFFXCombatant*> UFFXBattleSubsystem::GetCombatants() const { return ObjectPtrDecay(Latest().GetCombatants()); }
UFFXCombatant* UFFXBattleSubsystem::GetCombatant(int32 Number) const { return Latest().FindFighting(Number); }
UFFXCombatant* UFFXBattleSubsystem::GetChooser() const { return Latest().Find(Views->Choice.Get().Chooser); }
TArray<UFFXCombatant*> UFFXBattleSubsystem::GetTargets() const { return ObjectPtrDecay(Latest().FindAll(Views->Choice.Get().Targets)); }
TArray<UFFXSpellCast*> UFFXBattleSubsystem::GetSpells() const { return ObjectPtrDecay(Latest().GetSpells()); }
TArray<UFFXBattleEffect*> UFFXBattleSubsystem::GetEffects() const { return ObjectPtrDecay(Latest().GetEffects()); }

void UFFXBattleSubsystem::Refresh() const { Objects->Refresh(); }

const UFFXBattleObjects& UFFXBattleSubsystem::Latest() const
{
    Refresh();
    return *Objects;
}

const UFFXActorSubsystem& UFFXBattleSubsystem::Actors() const { return *GetWorld()->GetSubsystem<UFFXActorSubsystem>(); }

// Bot: While FFX swaps a member or brings in an aeon, the turn is still the one's who left.
UFFXCombatant* UFFXBattleSubsystem::GetTurnOf() const { return GetCombatant(Views->Battle.Get().TurnOf); }

TArray<UFFXCombatant*> UFFXBattleSubsystem::GetTurnOrder() const
{
    TArray<UFFXCombatant*> Order;
    for (const int32 Number : Views->Battle.Get().TurnOrder)
    {
        if (UFFXCombatant* Combatant = GetCombatant(Number)) Order.Add(Combatant);
    }
    return Order;
}

UFFXCombatant* UFFXBattleSubsystem::GetCombatantOf(const AActor* StandIn) const
{
    const int32 Slot = StandIn ? FFXActorEvents::SlotHeardBy(Actors(), *StandIn) : INDEX_NONE;
    if (Slot == INDEX_NONE) return nullptr;
    const TObjectPtr<UFFXCombatant>* Found = Latest().GetCombatants().FindByPredicate([Slot](const UFFXCombatant* Each) { return Each->GetRecord().ActorSlot == Slot; });
    return Found ? Found->Get() : nullptr;
}

UFFXSpellCast* UFFXBattleSubsystem::GetSpellOf(const AActor* StandIn) const
{
    const FFFXEffectState* State = StandIns->GetBoundState(StandIn);
    if (!State || State->Context.Family != EFFXEffectFamily::Spell) return nullptr;
    const TObjectPtr<UFFXSpellCast>* Found = Latest().GetSpells().FindByPredicate([&](const UFFXSpellCast* Each)
    {
        return Each->GetRecord().Caster == State->Context.Attacker.Chr && Each->GetCastNumber() == State->Context.Instance;
    });
    return Found ? Found->Get() : nullptr;
}

UFFXBattleEffect* UFFXBattleSubsystem::GetEffectOf(const AActor* StandIn) const
{
    const FFFXEffectState* State = StandIns->GetBoundState(StandIn);
    if (!State || State->Context.Family != EFFXEffectFamily::BattleEffect) return nullptr;
    const TObjectPtr<UFFXBattleEffect>* Found = Latest().GetEffects().FindByPredicate([&](const UFFXBattleEffect* Each) { return Each->GetInstance() == State->Context.Instance; });
    return Found ? Found->Get() : nullptr;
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
    const FTold Before = MoveTemp(*Told);
    FTold Now{ GetPhase(), Views->Battle.Get().FrontLine, {}, Session->GetGamesStarted() };
    for (UFFXCombatant* Combatant : GetCombatants()) Now.Combatants.Add(Combatant, Combatant->GetRecord());
    *Told = Now;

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
        OnMemberSwapped.Broadcast(Latest().Find(Left), Latest().Find(Joined));
    }
}

void UFFXBattleSubsystem::RaiseHappenings(const FFFXBattleHappenings& Happened)
{
    const UFFXTableReader& Tables = *GetWorld()->GetSubsystem<UFFXTableReader>();
    for (const FFFXTurnRecord& Turn : Happened.Turns)
    {
        UFFXCombatant* Combatant = GetCombatant(Turn.Chr);
        if (!Combatant) continue;
        OnAnyTurnStarted.Broadcast(Combatant);
        TurnHeard.Broadcast(Actors(), Combatant->GetRecord().ActorSlot, Combatant);
    }
    for (const FFFXActionRecord& Action : Happened.Actions) OnActionStarted.Broadcast(FFXBattleRecords::ToAction(Action, Tables, Latest()));
    for (const FFFXHitRecord& Record : Happened.Hits)
    {
        const FFFXHit Hit = FFXBattleRecords::ToHit(Record, Tables, Latest());
        OnAnyHit.Broadcast(Hit);
        if (Hit.Target) HitHeard.Broadcast(Actors(), Hit.Target->GetRecord().ActorSlot, Hit);
    }
}

void UFFXBattleSubsystem::RaiseChanges(const FTold& Before, const FTold& Now)
{
    // Bot: FFX fills everyone in as the battle sets off, which is no change to tell of.
    if (!IsBattle(Now.Phase) || Before.Phase == EFFXBattlePhase::None || Before.Phase == EFFXBattlePhase::Starting) return;

    for (UFFXCombatant* Combatant : GetCombatants())
    {
        const FFFXCombatantRecord& Is = Combatant->GetRecord();
        const FFFXCombatantRecord* Was = Before.Combatants.Find(Combatant);
        if (Was && *Was == Is) continue;

        OnCombatantChanged.Broadcast(Combatant);
        if (!Was) continue;

        if (Was->Hp != Is.Hp)
        {
            OnAnyHpChanged.Broadcast(Combatant, Was->Hp);
            HpHeard.Broadcast(Actors(), Is.ActorSlot, Combatant, Was->Hp);
        }
        if (Is.bDead && !Was->bDead)
        {
            OnAnyDefeated.Broadcast(Combatant);
            DefeatHeard.Broadcast(Actors(), Is.ActorSlot, Combatant);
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
    for (const UFFXCombatant* Combatant : GetCombatants()) Lines.Add(FFXStateText::Of(Combatant->GetRecord()));
    if (const UFFXCombatant* Chooser = GetChooser())
    {
        const FString Commands = FString::JoinBy(GetCommands(), TEXT(", "), [](const FFFXCommand& Each) { return Each.Name; });
        const FString Targets = FString::JoinBy(GetTargets(), TEXT(", "), [](const UFFXCombatant* Each) { return Each->GetName(); });
        Lines.Add(FString::Printf(TEXT("%s chooses from [%s], targets [%s]"), *Chooser->GetName(), *Commands, *Targets));
    }
    for (const UFFXSpellCast* Spell : GetSpells()) Lines.Add(TEXT("spell ") + FFXStateText::Of(Spell->GetRecord()));
    for (const UFFXBattleEffect* Effect : GetEffects()) Lines.Add(TEXT("effect ") + FFXStateText::Of(Effect->GetRecord()));
    Lines.Add(TEXT("rewards ") + FFXStateText::Of(GetRewards()));
    return FString::Join(Lines, TEXT("\n"));
}
