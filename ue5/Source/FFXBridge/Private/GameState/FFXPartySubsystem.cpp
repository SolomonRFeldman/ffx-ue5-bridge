#include "GameState/FFXPartySubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXCommand.h"
#include "GameState/FFXPartyMember.h"
#include "GameState/FFXPartyState.h"
#include "GameState/FFXSameGame.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartySubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartyTypes)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPartyRecords)

namespace
{
    constexpr int32 FirstAeon = 8;
    constexpr int32 CharacterCount = 18;
}

// Bot: What the events have told of.
struct FFFXPartyTold
{
    explicit FFFXPartyTold(const UFFXSessionSubsystem& InSession) : Session(InSession) {}

    // Bot: A subsystem the collection keeps for as long as the party's.
    const UFFXSessionSubsystem& Session;
    FFFXSameGame SameGame;
    FFFXPartyRecord Party;
    FFFXAbilitiesRecord Abilities;
    uint32 PartyRevision = 0;
    uint32 AbilitiesRevision = 0;
};

void UFFXPartySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    State = MakePimpl<FFFXPartyState>(*Collection.InitializeDependency<UFFXChannelSubsystem>(), *Collection.InitializeDependency<UFFXTableReader>());
    Told = MakePimpl<FFFXPartyTold>(*Collection.InitializeDependency<UFFXSessionSubsystem>());
    for (int32 Id = 0; Id < CharacterCount; ++Id) Characters.Add(UFFXPartyMember::Make(*this, *State, Id));
}

UFFXPartyMember* UFFXPartySubsystem::GetMember(int32 CharacterId) const
{
    return Characters.IsValidIndex(CharacterId) ? Characters[CharacterId].Get() : nullptr;
}

UFFXPartyMember* UFFXPartySubsystem::FindMemberWithModel(uint16 ModelId) const { return GetMember(State->WhoHasModel(ModelId)); }

TArray<UFFXPartyMember*> UFFXPartySubsystem::GetMembers() const { return InParty(false); }
TArray<UFFXPartyMember*> UFFXPartySubsystem::GetAeons() const { return InParty(true); }
TArray<UFFXPartyMember*> UFFXPartySubsystem::GetFrontline() const { return MembersOf(State->Party.Get().Frontline); }
TArray<UFFXPartyMember*> UFFXPartySubsystem::GetBackline() const { return MembersOf(State->Party.Get().Backline); }

TArray<UFFXPartyMember*> UFFXPartySubsystem::MembersOf(const TArray<int32>& Ids) const
{
    TArray<UFFXPartyMember*> Members;
    for (const int32 Id : Ids) Members.Add(GetMember(Id));
    return Members;
}

TArray<UFFXPartyMember*> UFFXPartySubsystem::InParty(bool bAeons) const
{
    TArray<UFFXPartyMember*> Members;
    for (UFFXPartyMember* Character : Characters)
    {
        if (Character->IsInParty() && Character->GetId() >= FirstAeon == bAeons) Members.Add(Character);
    }
    return Members;
}

void UFFXPartySubsystem::RaiseEvents()
{
    const bool bSameGame = Told->SameGame.Follow(Told->Session);
    const bool bPartyChanged = Told->PartyRevision != State->Party.GetRevision();
    const bool bAbilitiesChanged = Told->AbilitiesRevision != State->Abilities.GetRevision();
    if (!bPartyChanged && !bAbilitiesChanged) return;

    // Bot: Told is up to date before any handler runs.
    const FFFXPartyRecord PartyBefore = Told->Party;
    const FFFXAbilitiesRecord AbilitiesBefore = bAbilitiesChanged ? Told->Abilities : FFFXAbilitiesRecord();
    Told->Party = State->Party.Get();
    Told->PartyRevision = State->Party.GetRevision();
    if (bAbilitiesChanged) Told->Abilities = State->Abilities.Get();
    Told->AbilitiesRevision = State->Abilities.GetRevision();
    if (!bSameGame) return;

    const FFFXPartyRecord PartyNow = Told->Party;
    if (bPartyChanged) RaiseMembership(PartyBefore, PartyNow);
    if (bAbilitiesChanged) RaiseLearned(AbilitiesBefore, State->Abilities.Get(), PartyBefore);
}

void UFFXPartySubsystem::RaiseMembership(const FFFXPartyRecord& Before, const FFFXPartyRecord& Now)
{
    const int32 Count = FMath::Min(Before.Characters.Num(), Now.Characters.Num());
    for (int32 Id = 0; Id < Count; ++Id)
    {
        if (Before.Characters[Id].bInParty == Now.Characters[Id].bInParty) continue;
        (Now.Characters[Id].bInParty ? OnJoined : OnLeft).Broadcast(GetMember(Id));
    }
    if (Before.Frontline != Now.Frontline || Before.Backline != Now.Backline) OnFormationChanged.Broadcast();

    for (int32 Id = 0; Id < Count; ++Id)
    {
        if (Before.Characters[Id].bInParty && Now.Characters[Id].bInParty) RaiseCondition(Before.Characters[Id], Now.Characters[Id]);
    }
}

void UFFXPartySubsystem::RaiseCondition(const FFFXMemberRecord& Before, const FFFXMemberRecord& Now)
{
    UFFXPartyMember* Member = GetMember(Now.Id);
    if (Before.Hp != Now.Hp) Member->OnHpChanged.Broadcast(Member);
    if (Before.MaxHp != Now.MaxHp) Member->OnMaxHpChanged.Broadcast(Member);
    if (Before.Mp != Now.Mp) Member->OnMpChanged.Broadcast(Member);
    if (Before.MaxMp != Now.MaxMp) Member->OnMaxMpChanged.Broadcast(Member);
    if (!(Before.Stats == Now.Stats)) Member->OnStatsChanged.Broadcast(Member);

    // Bot: Spending one moves it from the levels left to those spent.
    const int32 LevelsGained = Now.SphereLevels + Now.SphereLevelsSpent - Before.SphereLevels - Before.SphereLevelsSpent;
    if (LevelsGained > 0) Member->OnSphereLevelGained.Broadcast(Member, LevelsGained);
}

void UFFXPartySubsystem::RaiseLearned(const FFFXAbilitiesRecord& Before, const FFFXAbilitiesRecord& Now, const FFFXPartyRecord& PartyBefore)
{
    const TArray<FFFXLearnedRecord> LearnedNow = Now.Characters;
    for (int32 Id = 0; Id < FMath::Min(Before.Characters.Num(), LearnedNow.Num()); ++Id)
    {
        UFFXPartyMember* Member = GetMember(Id);
        if (!PartyBefore.Characters.IsValidIndex(Id) || !PartyBefore.Characters[Id].bInParty || !Member->IsInParty()) continue;
        for (const int32 Command : LearnedNow[Id].Commands)
        {
            if (Before.Characters[Id].Commands.Contains(Command)) continue;
            Member->OnAbilityLearned.Broadcast(Member, State->Tables.Commands.Get(Command));
        }
    }
}

FString UFFXPartySubsystem::Describe() const
{
    const auto Names = [](const TArray<UFFXPartyMember*>& Members)
    {
        return FString::JoinBy(Members, TEXT(", "), [](const UFFXPartyMember* Member) { return Member->GetName(); });
    };
    TArray<FString> Lines = { TEXT("frontline: ") + Names(GetFrontline()), TEXT("backline: ") + Names(GetBackline()) };
    for (const UFFXPartyMember* Member : Characters)
    {
        if (!Member->IsInParty()) continue;
        const FString Abilities = FString::JoinBy(Member->GetAbilities(), TEXT(", "), [](const UFFXCommand* Ability) { return Ability->GetName(); });
        Lines.Add(FString::Printf(TEXT("%s %s\n    %s"), *Member->GetName(), *FFXStateText::Of(State->Of(Member->GetId())), *Abilities));
    }
    return FString::Join(Lines, TEXT("\n"));
}
