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
class UFFXBattleEffect;
class UFFXBattleObjects;
class UFFXCombatant;
class UFFXEffectRegistry;
class UFFXSessionSubsystem;
class UFFXSpellCast;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFFXBattleEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXBattleResultEvent, EFFXBattleResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXBattleRewardsEvent, const FFFXBattleRewards&, Rewards);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXBattleActionEvent, const FFFXBattleAction&, Action);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXHitEvent, const FFFXHit&, Hit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXCombatantEvent, UFFXCombatant*, Combatant);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXHpEvent, UFFXCombatant*, Combatant, int32, PreviousHp);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXMemberSwapEvent, UFFXCombatant*, Left, UFFXCombatant*, Joined);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXEffectStandInEvent, AActor*, StandIn);

using FFFXHeardHit = TFFXActorEvent<const FFFXHit&>;
using FFFXHeardCombatant = TFFXActorEvent<UFFXCombatant*>;
using FFFXHeardHp = TFFXActorEvent<UFFXCombatant*, int32>;

// The battle FFX is in: who fights and how they are, whose turn it is, what they do to each other, and the spells and effects FFX
// plays for it.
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
    FFXBRIDGE_API TArray<UFFXCombatant*> GetCombatants() const;

    // Who has FFX's number for someone in battle, or nobody when they aren't in the fight: 0-6 the party, 7 Seymour, 8-17 the aeons,
    // 20-27 the enemies.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API UFFXCombatant* GetCombatant(int32 Number) const;

    // The one a Blueprint stands in for, or for a weapon the one holding it; nobody when they aren't in the fight.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DefaultToSelf = "StandIn"))
    FFXBRIDGE_API UFFXCombatant* GetCombatantOf(const AActor* StandIn) const;

    // Whose turn it is, or nobody between turns.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API UFFXCombatant* GetTurnOf() const;

    // Who FFX expects to have the next turns, as its turn list shows them. While the player looks at a command, it starts with the
    // one choosing it.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<UFFXCombatant*> GetTurnOrder() const;

    // Who waits for the player to choose what they do, or nobody.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API UFFXCombatant* GetChooser() const;

    // What the list open now lets the player choose from, or nothing. Which one the cursor is on is the menu's to say.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const TArray<FFFXCommand>& GetCommands() const;

    // Who the player is aiming at, while they pick a target.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<UFFXCombatant*> GetTargets() const;

    // What the last battle gave, as its rewards screen shows. Nothing until that opens.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API const FFFXBattleRewards& GetRewards() const;

    // The spells FFX is playing.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<UFFXSpellCast*> GetSpells() const;

    // The other effects FFX is playing in the battle.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<UFFXBattleEffect*> GetEffects() const;

    // The spell a Blueprint stands in for or adds to; none when it does for none, or the spell is over.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DefaultToSelf = "StandIn"))
    FFXBRIDGE_API UFFXSpellCast* GetSpellOf(const AActor* StandIn) const;

    // The effect a Blueprint stands in for or adds to; none when it does for none, or the effect is over.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DefaultToSelf = "StandIn"))
    FFXBRIDGE_API UFFXBattleEffect* GetEffectOf(const AActor* StandIn) const;

    // Bot: Someone a spell or effect playing now involves, as effects need them: their model's points, size and weapon. Its points
    // are where their stand-in is this frame.
    FFXBRIDGE_API bool TryGetEffectCharacter(int32 Number, FFFXEffectCharacter& Character) const;

    // Bot: For its combatants, spells and effects: has them say what FFX's latest update does.
    void Refresh() const;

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

    // Someone's HP, statuses, stats or anything else a combatant says of them changed, or they joined the fight.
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
    struct FTold;

    void RaiseStart(const FTold& Before, const FTold& Now);
    void RaiseHappenings(const FFFXBattleHappenings& Happened);
    void RaiseChanges(const FTold& Before, const FTold& Now);
    void RaiseSwaps(const FTold& Before, const FTold& Now);
    void RaiseEnd(const FTold& Before, const FTold& Now);
    const UFFXActorSubsystem& Actors() const;
    const UFFXBattleObjects& Latest() const;

    TPimplPtr<FFFXBattleViews> Views;
    TPimplPtr<FFFXBattleHappenings> Happenings;
    UPROPERTY(Transient)
    TObjectPtr<UFFXBattleObjects> Objects;
    UPROPERTY(Transient)
    TObjectPtr<UFFXSessionSubsystem> Session;
    UPROPERTY(Transient)
    TObjectPtr<UFFXEffectRegistry> StandIns;
    TPimplPtr<FTold> Told;

    FFFXHeardHit HitHeard;
    FFFXHeardCombatant TurnHeard;
    FFFXHeardHp HpHeard;
    FFFXHeardCombatant DefeatHeard;
};
