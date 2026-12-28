#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXActorEvent.h"
#include "GameState/FFXBattleTypes.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXBattleSubsystem.generated.h"

class FFFXBattleHappenings;
class FFFXBattleViews;
class UFFXActorSubsystem;
class UFFXEffectRegistry;
class UFFXSessionSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFFXBattleEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXBattleResultEvent, EFFXBattleResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXBattleRewardsEvent, const FFFXBattleRewards&, Rewards);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXBattleActionEvent, const FFFXBattleAction&, Action);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXHitEvent, const FFFXHit&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXCombatantEvent, const FFFXCombatant&, Combatant);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXHpEvent, const FFFXCombatant&, Combatant, int32, PreviousHp);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXMemberSwapEvent, int32, Left, int32, Joined);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXEffectStandInEvent, AActor*, StandIn);

using FFFXHeardHit = TFFXActorEvent<const FFFXHit&>;
using FFFXHeardCombatant = TFFXActorEvent<const FFFXCombatant&>;
using FFFXHeardHp = TFFXActorEvent<const FFFXCombatant&, int32>;

// The battle FFX is in: who fights and how they are, whose turn it is, what they do to each other, and the spells and effects FFX
// plays for it. Everyone in it is named by FFX's number for them, as in FFFXCombatant.
UCLASS(MinimalAPI)
class UFFXBattleSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API EFFXBattlePhase GetPhase() const;

    // From when FFX sets off for a battle until its victory poses are over. False on the screen with its rewards.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsInBattle() const;

    // FFX's own name for the battle, e.g. "bsil05_00"; empty outside one.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const FString& GetEncounter() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API EFFXAmbush GetAmbush() const;

    // The battle is under water. The room it is in can say otherwise.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsUnderwater() const;

    // Everyone in the fight, defeated enemies too, but not the members in reserve.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<FFFXCombatant>& GetCombatants() const;

    // False when nobody of that number is in the fight.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool GetCombatant(int32 Number, FFFXCombatant& Combatant) const;

    // The one a Blueprint stands in for, or for a weapon the one holding it; false when they aren't in the fight.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DefaultToSelf = "StandIn"))
    FFXBRIDGE_API bool GetCombatantOf(const AActor* StandIn, FFFXCombatant& Combatant) const;

    // Whose turn it is, or -1 between turns.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetTurnOf() const;

    // Who FFX expects to have the next turns, as its turn list shows them. While the player looks at a command, it starts with the
    // one choosing it.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<int32>& GetTurnOrder() const;

    // Who waits for the player to choose what they do, or -1.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetChooser() const;

    // What the list open now lets the player choose from, or nothing. Which one the cursor is on is the menu's to say.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<FFFXCommand>& GetCommands() const;

    // Who the player is aiming at, while they pick a target.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<int32>& GetTargets() const;

    // What the last battle gave, as its rewards screen shows. Nothing until that opens.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const FFFXBattleRewards& GetRewards() const;

    // The spells FFX is playing.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<FFFXSpellCast>& GetSpells() const;

    // The other effects FFX is playing in the battle.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<FFFXBattleEffect>& GetEffects() const;

    // The spell a Blueprint stands in for or adds to; false when it does for none, or the spell is over.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DefaultToSelf = "StandIn"))
    FFXBRIDGE_API bool GetSpellOf(const AActor* StandIn, FFFXSpellCast& Spell) const;

    // The effect a Blueprint stands in for or adds to; false when it does for none, or the effect is over.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DefaultToSelf = "StandIn"))
    FFXBRIDGE_API bool GetEffectOf(const AActor* StandIn, FFFXBattleEffect& Effect) const;

    // The actors replacing a spell, or with Added those playing beside it; one for each target.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<AActor*> GetSpellStandIns(const FFFXSpellCast& Spell, bool bAdded = false) const;

    // The actors replacing an effect, or with Added those playing beside it.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<AActor*> GetEffectStandIns(const FFFXBattleEffect& Effect, bool bAdded = false) const;

    // Bot: Someone a spell or effect playing now involves, as effects need them: their model's points, size and weapon. Its points
    // are where their stand-in is this frame.
    FFXBRIDGE_API bool TryGetEffectCharacter(int32 Number, FFFXEffectCharacter& Character) const;

    // The fight is on.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXBattleEvent OnStarted;

    // The fight is decided. The victory poses follow, and then the rewards.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXBattleResultEvent OnEnded;

    // The screen with what the battle gave opened. It opens after an escape too, with nothing won, and not after
    // every battle a script starts.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXBattleRewardsEvent OnRewards;

    // Someone begins to carry out a command: an attack, a spell, an item, a counter.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXBattleActionEvent OnActionStarted;

    // Someone's HP, statuses, stats or anything else GetCombatants says of them changed, or they joined the fight.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXCombatantEvent OnCombatantChanged;

    // The player swapped one member for another. An aeon's coming and going isn't one.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXMemberSwapEvent OnMemberSwapped;

    // Anything a command, poison or regen does to anyone: also a miss, and what does no damage, such as Haste or Defend. For one character's alone, use Listen For Hits.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXHitEvent OnAnyHit;

    // Anyone gets their turn. For one character's alone, use Listen For Turns.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXCombatantEvent OnAnyTurnStarted;

    // Anyone has other HP than before. For one character's alone, use Listen For HP Changes.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle", meta = (DisplayName = "On Any HP Changed"))
    FFFXHpEvent OnAnyHpChanged;

    // Anyone falls. For one character's alone, use Listen For Defeat.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXCombatantEvent OnAnyDefeated;

    // A Blueprint began to stand in for a spell or an effect, or to play beside one.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXEffectStandInEvent OnStandInAppeared;

    // One is about to go, as its spell or effect is over or something else stands in now.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Battle")
    FFFXEffectStandInEvent OnStandInLeft;

    // The same four for one character alone: the one StandIn stands in for, or for a weapon the one holding it. From BeginPlay on,
    // as in Battle->OnHit(this).AddUObject(this, &AMyStandIn::HandleHit). Blueprints have the Listen For nodes.
    FFXBRIDGE_API FFFXHeardHit::FHeard& OnHit(const AActor* StandIn);
    FFXBRIDGE_API FFFXHeardCombatant::FHeard& OnTurnStarted(const AActor* StandIn);
    FFXBRIDGE_API FFFXHeardHp::FHeard& OnHpChanged(const AActor* StandIn);
    FFXBRIDGE_API FFFXHeardCombatant::FHeard& OnDefeated(const AActor* StandIn);

private:
    // Bot: What the events have told of.
    struct FTold
    {
        EFFXBattlePhase Phase = EFFXBattlePhase::None;
        TArray<int32> FrontLine;
        TArray<FFFXCombatant> Combatants;
        uint32 GamesStarted = 0;
    };

    void RaiseStart(const FTold& Before, const FTold& Now);
    void RaiseHappenings(const FFFXBattleHappenings& Happened);
    void RaiseChanges(const FTold& Before, const FTold& Now);
    void RaiseSwaps(const FTold& Before, const FTold& Now);
    void RaiseEnd(const FTold& Before, const FTold& Now);
    const UFFXActorSubsystem& Actors() const;
    const FFFXCombatant* Find(int32 Number) const;

    TPimplPtr<FFFXBattleViews> Views;
    TPimplPtr<FFFXBattleHappenings> Happenings;
    UPROPERTY(Transient)
    TObjectPtr<UFFXSessionSubsystem> Session;
    UPROPERTY(Transient)
    TObjectPtr<UFFXEffectRegistry> StandIns;
    FTold Told;

    FFFXHeardHit HitHeard;
    FFFXHeardCombatant TurnHeard;
    FFFXHeardHp HpHeard;
    FFFXHeardCombatant DefeatHeard;
};
