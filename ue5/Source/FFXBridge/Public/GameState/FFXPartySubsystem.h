#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXPartyTypes.h"
#include "Templates/PimplPtr.h"
#include "FFXPartySubsystem.generated.h"

class FFFXPartyState;
class UFFXPartyMember;
struct FFFXAbilitiesRecord;
struct FFFXMemberRecord;
struct FFFXPartyRecord;
struct FFFXPartyTold;

// Who travels with the player, the aeons too, and who of them fights. Each member answers for themselves.
UCLASS(MinimalAPI)
class UFFXPartySubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // One of FFX's own, in the party or not, by FFX's number for them: 0-6 the party, 7 Seymour, 8-17 the aeons. None for any other
    // number, such as a monster's.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API UFFXPartyMember* GetMember(int32 CharacterId) const;

    // Everyone in the party now, in the front line or not, without the aeons.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetMembers() const;

    // The aeons Yuna has.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetAeons() const;

    // The up to three who fight, in FFX's order. While Yuna has an aeon out, that aeon alone.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetFrontLine() const;

    // Those who can be switched in, in FFX's order.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetReserves() const;

    // Someone joined the party, or Yuna got an aeon. None of the other events tells of what they joined with.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyMemberEvent OnJoined;

    // Someone left the party, also for as long as the story takes them away.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyMemberEvent OnLeft;

    // The front line or the reserves changed, or their order.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyEvent OnFormationChanged;

    // Someone in the party has other HP or MP, in a battle or out of it.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyMemberEvent OnHealthChanged;

    // Someone in the party has another stat, max HP and max MP included.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyMemberEvent OnStatsChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXSphereLevelEvent OnLevelGained;

    // Fires once for each ability learned.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXAbilityEvent OnAbilityLearned;

private:
    TArray<UFFXPartyMember*> MembersOf(const TArray<int32>& Ids) const;
    TArray<UFFXPartyMember*> InParty(bool bAeons) const;
    void RaiseMembership(const FFFXPartyRecord& Before, const FFFXPartyRecord& Now);
    void RaiseCondition(const FFFXMemberRecord& Before, const FFFXMemberRecord& Now);
    void RaiseLearned(const FFFXAbilitiesRecord& Before, const FFFXAbilitiesRecord& Now, const FFFXPartyRecord& PartyBefore);

    // Bot: All of FFX's own, by their ids.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXPartyMember>> Characters;

    TPimplPtr<FFFXPartyState> State;
    TPimplPtr<FFFXPartyTold> Told;
};
