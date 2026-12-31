#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXEffectContext.h"
#include "GameState/FFXElement.h"
#include "GameState/FFXTableTypes.h"
#include "FFXBattleTypes.generated.h"

class UFFXCombatant;

// Bot: Each enum is numbered as the mod's, in BattleRecord.cs.

UENUM(BlueprintType)
enum class EFFXBattlePhase : uint8
{
    None,
    // FFX sets off for the battle and brings everyone in.
    Starting,
    Fighting,
    // The fight is decided: victory poses, or the party fleeing or falling.
    Ending,
    // The screen with what the battle gave is open.
    Results
};

UENUM(BlueprintType)
enum class EFFXBattleResult : uint8
{
    // It isn't decided yet.
    None,
    Lost,
    Won,
    // Also when a script ends the battle, which FFX treats as an escape.
    PartyEscaped,
    EnemiesEscaped
};

UENUM(BlueprintType)
enum class EFFXAmbush : uint8
{
    None,
    // The party strikes first.
    ByParty,
    ByEnemies
};

UENUM(BlueprintType)
enum class EFFXHitCause : uint8
{
    // A command: an attack, a spell, an item, a counter.
    Command,
    Poison,
    Regen
};

// A status someone in the fight has now.
USTRUCT(BlueprintType)
struct FFFXCurrentStatus
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXStatus Status = EFFXStatus::Death;

    // Its own turns until it wears off, or for Doom until it falls; 0 when that has no count.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 TurnsLeft = 0;

    bool operator==(const FFFXCurrentStatus& Other) const = default;
};

// One hit on someone in the fight. An attack that strikes several times makes several. C++ keeps one in a UPROPERTY, as it names
// combatants.
USTRUCT(BlueprintType)
struct FFFXHit
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TObjectPtr<UFFXCombatant> Target;

    // Nobody for poison and regen.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TObjectPtr<UFFXCombatant> Attacker;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXHitCause Cause = EFFXHitCause::Command;

    // What made the hit, when its cause is a command.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXCommand Command;

    // It may have missed, or its target been immune to it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXHitOutcome Outcome = EFFXHitOutcome::Landed;

    // The hit's own, those the attacker's weapon adds included.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> Elements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bCritical = false;

    // The target's Protect halved this physical damage, or their Shell this magical damage.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHalvedByProtect = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHalvedByShell = false;

    // Which of the amounts below it deals.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesHp = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesMp = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesCtb = false;

    // Negative heals. The whole amount, also what is more than the HP they had left or had room for.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 HpDamage = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MpDamage = 0;

    // How far it sets back the target's next turn.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 CtbDamage = 0;
};

// Someone carries out a command.
USTRUCT(BlueprintType)
struct FFFXBattleAction
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TObjectPtr<UFFXCombatant> Attacker;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXCommand Command;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<TObjectPtr<UFFXCombatant>> Targets;
};

USTRUCT(BlueprintType)
struct FFFXItemReward
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXItem Item;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Count = 0;
};

USTRUCT(BlueprintType)
struct FFFXGearReward
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    // The party member it is made for.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Owner = INDEX_NONE;

    // Else it is armour.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bIsWeapon = false;

    // How many abilities it has room for.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Slots = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXGearAbility> Abilities;
};

// What a battle gave the party.
USTRUCT(BlueprintType)
struct FFFXBattleRewards
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Gil = 0;

    // Each member's AP, by their number.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TMap<int32, int32> Ap;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXItemReward> Items;

    // FFX's number for a key item, or 0.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 KeyItem = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXGearReward> Gear;
};
