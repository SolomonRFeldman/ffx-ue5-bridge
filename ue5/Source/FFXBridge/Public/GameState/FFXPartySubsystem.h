#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXPartyTypes.h"
#include "Templates/PimplPtr.h"
#include "FFXPartySubsystem.generated.h"

class FFFXPartyState;
struct FFFXAbilitiesRecord;
struct FFFXLearnedRecord;
struct FFFXMemberRecord;
struct FFFXPartyRecord;

// Who travels with the player, the aeons too, and how each of them is. A character is asked about by FFX's own number for them:
// 0-6 the party, 7 Seymour, 8-17 the aeons. In a battle it gives what is true there now, from HP to who is in the front line.
UCLASS(MinimalAPI)
class UFFXPartySubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // Everyone in the party now, in the front line or not, without the aeons.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<FFFXCharacter> GetMembers() const;

    // The aeons Yuna has.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<FFFXCharacter> GetAeons() const;

    // Whether they are in the party now, or for an aeon, whether Yuna has it.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API bool IsInParty(int32 CharacterId) const;

    // The up to three who fight, in FFX's order. While Yuna has an aeon out, that aeon alone.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<FFFXCharacter> GetFrontLine() const;

    // Those who can be switched in, in FFX's order.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<FFFXCharacter> GetReserves() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API bool IsInFrontLine(int32 CharacterId) const;

    // 0 while knocked out. FFX brings the fallen back with 1 as a battle ends, and in a battle a heal can leave it above the maximum.
    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get HP"))
    FFXBRIDGE_API int32 GetHp(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get Max HP"))
    FFXBRIDGE_API int32 GetMaxHp(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get MP"))
    FFXBRIDGE_API int32 GetMp(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get Max MP"))
    FFXBRIDGE_API int32 GetMaxMp(int32 CharacterId) const;

    // Like every stat here, with what their gear adds.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetStrength(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetDefense(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetMagic(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetMagicDefense(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetAgility(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetLuck(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetEvasion(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetAccuracy(int32 CharacterId) const;

    // How full their overdrive gauge is, from 0 to 1.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API float GetOverdriveGauge(int32 CharacterId) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API bool IsOverdriveReady(int32 CharacterId) const;

    // The mode that fills their gauge now.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API EFFXOverdriveMode GetOverdriveMode(int32 CharacterId) const;

    // The modes they can choose from.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<EFFXOverdriveMode> GetLearnedOverdriveModes(int32 CharacterId) const;

    // Everything they can do in battle: FFX's basic commands such as Attack, their skills and spells, and their overdrives.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<FFFXCommand> GetAbilities(int32 CharacterId) const;

    // Whether they have learned a command, by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API bool HasAbility(int32 CharacterId, int32 CommandId) const;

    // The AP they have towards their next sphere level.
    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get AP"))
    FFXBRIDGE_API int32 GetAp(int32 CharacterId) const;

    // The sphere levels they have left to move with on the Sphere Grid.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetSphereLevels(int32 CharacterId) const;

    // How many enemies they have defeated.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetKills(int32 CharacterId) const;

    // Someone joined the party, or Yuna got an aeon. None of the other events tells of what they joined with.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXCharacterEvent OnJoined;

    // Someone left the party, also for as long as the story takes them away.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXCharacterEvent OnLeft;

    // The front line or the reserves changed, or their order.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyEvent OnFormationChanged;

    // Someone in the party has other HP or MP, in a battle or out of it.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXCharacterEvent OnHealthChanged;

    // Someone in the party has another stat, max HP and max MP included.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXCharacterEvent OnStatsChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXSphereLevelEvent OnLevelGained;

    // Fires once for each ability learned.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXAbilityEvent OnAbilityLearned;

private:
    const FFFXMemberRecord& Of(int32 CharacterId) const;
    const FFFXLearnedRecord& LearnedBy(int32 CharacterId) const;
    void RaiseMembership(const FFFXPartyRecord& Before, const FFFXPartyRecord& Now);
    void RaiseCondition(const FFFXMemberRecord& Before, const FFFXMemberRecord& Now);
    void RaiseLearned(const FFFXAbilitiesRecord& Before, const FFFXAbilitiesRecord& Now, const FFFXPartyRecord& PartyBefore);

    TPimplPtr<FFFXPartyState> State;
};
