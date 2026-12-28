#include "GameState/FFXPartySubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXPartyRecords.h"
#include "GameState/FFXSameGame.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartySubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartyTypes)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartyRecords)

namespace
{
    constexpr int32 FirstAeon = 8;

    TArray<int32> InParty(const FFFXPartyRecord& Party, bool bAeons)
    {
        TArray<int32> Ids;
        for (const FFFXMemberRecord& Character : Party.Characters)
        {
            if (Character.bInParty && Character.Id >= FirstAeon == bAeons) Ids.Add(Character.Id);
        }
        return Ids;
    }

    template <typename TRecord>
    const TRecord& Find(const TArray<TRecord>& Characters, int32 CharacterId)
    {
        if (ensureMsgf(Characters.IsValidIndex(CharacterId), TEXT("FFXBridge: asked the party about character %d. FFX numbers its own 0 to 17."), CharacterId))
        {
            return Characters[CharacterId];
        }
        static const TRecord Nobody;
        return Nobody;
    }
}

class FFFXPartyState
{
public:
    FFFXPartyState(UFFXChannelSubsystem& Channels, const UFFXSessionSubsystem& InSession, const UFFXTableReader& InTables) : Session(InSession), Tables(InTables)
    {
        Party.Open(TEXT("party"), Channels.ReceiveState<FFFXPartyRecord>(TEXT("ffx.party")), [](const FFFXPartyRecord& Sent) { return Sent; });
        Abilities.Open(TEXT("abilities"), Channels.ReceiveState<FFFXAbilitiesRecord>(TEXT("ffx.party.abilities")), [](const FFFXAbilitiesRecord& Sent) { return Sent; });
    }

    // Bot: The subsystems the collection keeps for as long as this one.
    const UFFXSessionSubsystem& Session;
    const UFFXTableReader& Tables;

    TFFXStateView<FFFXPartyRecord, FFFXPartyRecord> Party;
    TFFXStateView<FFFXAbilitiesRecord, FFFXAbilitiesRecord> Abilities;

    // Bot: What the events have told of.
    FFFXSameGame SameGame;
    FFFXPartyRecord ToldParty;
    FFFXAbilitiesRecord ToldAbilities;
    uint32 ToldPartyRevision = 0;
    uint32 ToldAbilitiesRevision = 0;
};

void UFFXPartySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    State = MakePimpl<FFFXPartyState>(
        *Collection.InitializeDependency<UFFXChannelSubsystem>(),
        *Collection.InitializeDependency<UFFXSessionSubsystem>(),
        *Collection.InitializeDependency<UFFXTableReader>());
}

const FFFXMemberRecord& UFFXPartySubsystem::Of(int32 CharacterId) const { return Find(State->Party.Get().Characters, CharacterId); }
const FFFXLearnedRecord& UFFXPartySubsystem::LearnedBy(int32 CharacterId) const { return Find(State->Abilities.Get().Characters, CharacterId); }

TArray<FFFXCharacter> UFFXPartySubsystem::GetMembers() const { return State->Tables.Characters.Describe(InParty(State->Party.Get(), false)); }
TArray<FFFXCharacter> UFFXPartySubsystem::GetAeons() const { return State->Tables.Characters.Describe(InParty(State->Party.Get(), true)); }
TArray<FFFXCharacter> UFFXPartySubsystem::GetFrontLine() const { return State->Tables.Characters.Describe(State->Party.Get().FrontLine); }
TArray<FFFXCharacter> UFFXPartySubsystem::GetReserves() const { return State->Tables.Characters.Describe(State->Party.Get().Reserves); }
bool UFFXPartySubsystem::IsInParty(int32 CharacterId) const { return Of(CharacterId).bInParty; }
bool UFFXPartySubsystem::IsInFrontLine(int32 CharacterId) const { return State->Party.Get().FrontLine.Contains(CharacterId); }

int32 UFFXPartySubsystem::GetHp(int32 CharacterId) const { return Of(CharacterId).Hp; }
int32 UFFXPartySubsystem::GetMaxHp(int32 CharacterId) const { return Of(CharacterId).Stats.MaxHp; }
int32 UFFXPartySubsystem::GetMp(int32 CharacterId) const { return Of(CharacterId).Mp; }
int32 UFFXPartySubsystem::GetMaxMp(int32 CharacterId) const { return Of(CharacterId).Stats.MaxMp; }
int32 UFFXPartySubsystem::GetStrength(int32 CharacterId) const { return Of(CharacterId).Stats.Strength; }
int32 UFFXPartySubsystem::GetDefense(int32 CharacterId) const { return Of(CharacterId).Stats.Defense; }
int32 UFFXPartySubsystem::GetMagic(int32 CharacterId) const { return Of(CharacterId).Stats.Magic; }
int32 UFFXPartySubsystem::GetMagicDefense(int32 CharacterId) const { return Of(CharacterId).Stats.MagicDefense; }
int32 UFFXPartySubsystem::GetAgility(int32 CharacterId) const { return Of(CharacterId).Stats.Agility; }
int32 UFFXPartySubsystem::GetLuck(int32 CharacterId) const { return Of(CharacterId).Stats.Luck; }
int32 UFFXPartySubsystem::GetEvasion(int32 CharacterId) const { return Of(CharacterId).Stats.Evasion; }
int32 UFFXPartySubsystem::GetAccuracy(int32 CharacterId) const { return Of(CharacterId).Stats.Accuracy; }

float UFFXPartySubsystem::GetOverdriveGauge(int32 CharacterId) const
{
    const FFFXMemberRecord& Character = Of(CharacterId);
    return Character.FullOverdriveCharge > 0 ? static_cast<float>(Character.OverdriveCharge) / Character.FullOverdriveCharge : 0.0f;
}

bool UFFXPartySubsystem::IsOverdriveReady(int32 CharacterId) const { return GetOverdriveGauge(CharacterId) >= 1.0f; }
EFFXOverdriveMode UFFXPartySubsystem::GetOverdriveMode(int32 CharacterId) const { return Of(CharacterId).OverdriveMode; }
int32 UFFXPartySubsystem::GetAp(int32 CharacterId) const { return Of(CharacterId).Ap; }
int32 UFFXPartySubsystem::GetSphereLevels(int32 CharacterId) const { return Of(CharacterId).SphereLevels; }
int32 UFFXPartySubsystem::GetKills(int32 CharacterId) const { return Of(CharacterId).Kills; }

TArray<EFFXOverdriveMode> UFFXPartySubsystem::GetLearnedOverdriveModes(int32 CharacterId) const
{
    return LearnedBy(CharacterId).OverdriveModes;
}

TArray<FFFXCommand> UFFXPartySubsystem::GetAbilities(int32 CharacterId) const
{
    return State->Tables.Commands.Describe(LearnedBy(CharacterId).Commands);
}

bool UFFXPartySubsystem::HasAbility(int32 CharacterId, int32 CommandId) const
{
    return LearnedBy(CharacterId).Commands.Contains(CommandId);
}

void UFFXPartySubsystem::RaiseEvents()
{
    const bool bSameGame = State->SameGame.Follow(State->Session);
    const bool bPartyChanged = State->ToldPartyRevision != State->Party.GetRevision();
    const bool bAbilitiesChanged = State->ToldAbilitiesRevision != State->Abilities.GetRevision();
    if (!bPartyChanged && !bAbilitiesChanged) return;

    // Bot: Told is up to date before any handler runs.
    const FFFXPartyRecord PartyBefore = State->ToldParty;
    const FFFXAbilitiesRecord AbilitiesBefore = bAbilitiesChanged ? State->ToldAbilities : FFFXAbilitiesRecord();
    State->ToldParty = State->Party.Get();
    State->ToldPartyRevision = State->Party.GetRevision();
    if (bAbilitiesChanged) State->ToldAbilities = State->Abilities.Get();
    State->ToldAbilitiesRevision = State->Abilities.GetRevision();
    if (!bSameGame) return;

    const FFFXPartyRecord PartyNow = State->ToldParty;
    if (bPartyChanged) RaiseMembership(PartyBefore, PartyNow);
    if (bAbilitiesChanged) RaiseLearned(AbilitiesBefore, State->Abilities.Get(), PartyBefore);
}

void UFFXPartySubsystem::RaiseMembership(const FFFXPartyRecord& Before, const FFFXPartyRecord& Now)
{
    const int32 Count = FMath::Min(Before.Characters.Num(), Now.Characters.Num());
    for (int32 Id = 0; Id < Count; ++Id)
    {
        if (Before.Characters[Id].bInParty == Now.Characters[Id].bInParty) continue;
        (Now.Characters[Id].bInParty ? OnJoined : OnLeft).Broadcast(State->Tables.Characters.Describe(Id));
    }
    if (Before.FrontLine != Now.FrontLine || Before.Reserves != Now.Reserves) OnFormationChanged.Broadcast();

    for (int32 Id = 0; Id < Count; ++Id)
    {
        if (Before.Characters[Id].bInParty && Now.Characters[Id].bInParty) RaiseCondition(Before.Characters[Id], Now.Characters[Id]);
    }
}

void UFFXPartySubsystem::RaiseCondition(const FFFXMemberRecord& Before, const FFFXMemberRecord& Now)
{
    if (Before.Hp != Now.Hp || Before.Mp != Now.Mp) OnHealthChanged.Broadcast(State->Tables.Characters.Describe(Now.Id));
    if (!(Before.Stats == Now.Stats)) OnStatsChanged.Broadcast(State->Tables.Characters.Describe(Now.Id));

    // Bot: Spending one moves it from the levels left to those spent.
    const int32 LevelsGained = Now.SphereLevels + Now.SphereLevelsSpent - Before.SphereLevels - Before.SphereLevelsSpent;
    if (LevelsGained > 0) OnLevelGained.Broadcast(State->Tables.Characters.Describe(Now.Id), LevelsGained);
}

void UFFXPartySubsystem::RaiseLearned(const FFFXAbilitiesRecord& Before, const FFFXAbilitiesRecord& Now, const FFFXPartyRecord& PartyBefore)
{
    const TArray<FFFXLearnedRecord> LearnedNow = Now.Characters;
    for (int32 Id = 0; Id < FMath::Min(Before.Characters.Num(), LearnedNow.Num()); ++Id)
    {
        if (!PartyBefore.Characters.IsValidIndex(Id) || !PartyBefore.Characters[Id].bInParty) continue;
        for (const int32 Command : LearnedNow[Id].Commands)
        {
            if (Before.Characters[Id].Commands.Contains(Command)) continue;
            OnAbilityLearned.Broadcast(State->Tables.Characters.Describe(Id), State->Tables.Commands.Describe(Command));
        }
    }
}

FString UFFXPartySubsystem::Describe() const
{
    const FFFXPartyRecord& Party = State->Party.Get();
    const auto Names = [](const TArray<FFFXCharacter>& Characters)
    {
        return FString::JoinBy(Characters, TEXT(", "), [](const FFFXCharacter& Character) { return Character.Name; });
    };
    TArray<FString> Lines = { TEXT("front line: ") + Names(GetFrontLine()), TEXT("reserves: ") + Names(GetReserves()) };
    for (const FFFXMemberRecord& Character : Party.Characters)
    {
        if (!Character.bInParty) continue;
        const FString Abilities = FString::JoinBy(GetAbilities(Character.Id), TEXT(", "), [](const FFFXCommand& Ability) { return Ability.Name; });
        Lines.Add(FString::Printf(TEXT("%s %s\n    %s"), *State->Tables.Characters.Describe(Character.Id).Name, *FFXStateText::Of(Character), *Abilities));
    }
    return FString::Join(Lines, TEXT("\n"));
}
