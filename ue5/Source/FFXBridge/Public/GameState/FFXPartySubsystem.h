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

// Who travels with the player, the aeons too, and who of them fights. Each member answers for themselves, and has the events about them.
UCLASS(MinimalAPI)
class UFFXPartySubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // Anyone who can be in the party, there now or not, by FFX's number for them: 0-6 the party, 7 Seymour, 8-17 the aeons. None for
    // any other number, such as a monster's.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API UFFXPartyMember* GetMember(int32 CharacterId) const;

    // Everyone in the party now, in the frontline or not, without the aeons.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetMembers() const;

    // The aeons Yuna has.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetAeons() const;

    // The up to three who fight, in FFX's order. While Yuna has an aeon out, that aeon alone.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetFrontline() const;

    // Those in the party who aren't fighting but can be switched in, in FFX's order.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXPartyMember*> GetBackline() const;

    // Someone joined the party, or Yuna got an aeon. Their HP, stat, level and ability events don't tell of what they joined with.
    // Not for the party a loaded save or a new game brings: Session's OnGameLoaded and OnNewGameStarted tell of that.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyMemberEvent OnJoined;

    // Someone left the party, also for as long as the story takes them away.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyMemberEvent OnLeft;

    // The frontline or the backline changed, or their order.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyEvent OnFormationChanged;

    // Bot: An actor's own, for who it is.
    UFFXPartyMember* FindMemberWithModel(uint16 ModelId) const;

private:
    TArray<UFFXPartyMember*> MembersOf(const TArray<int32>& Ids) const;
    TArray<UFFXPartyMember*> InParty(bool bAeons) const;
    void RaiseMembership(const FFFXPartyRecord& Before, const FFFXPartyRecord& Now);
    void RaiseCondition(const FFFXMemberRecord& Before, const FFFXMemberRecord& Now);
    void RaiseLearned(const FFFXAbilitiesRecord& Before, const FFFXAbilitiesRecord& Now, const FFFXPartyRecord& PartyBefore);

    // Bot: All 18, by their ids.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXPartyMember>> Characters;

    TPimplPtr<FFFXPartyState> State;
    TPimplPtr<FFFXPartyTold> Told;
};
