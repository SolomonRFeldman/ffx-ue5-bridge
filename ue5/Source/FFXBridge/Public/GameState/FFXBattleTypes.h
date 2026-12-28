#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "Effects/FFXEffectContext.h"
#include "GameState/FFXElement.h"
#include "GameState/FFXTableTypes.h"
#include "FFXBattleTypes.generated.h"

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

// Someone in the fight, as they are now. A defeated enemy stays among them until the battle ends.
USTRUCT(BlueprintType)
struct FFFXCombatant
{
    GENERATED_BODY()

    // FFX's number for them in battle: 0-6 the party, 7 Seymour, 8-17 the aeons, 20-27 the enemies.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Number = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bIsEnemy = false;

    // An enemy's in FFX's table of monsters, for Get FFX Monster; 0 for anyone else.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MonsterId = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDefeated = false;

    // Defeated by damage far beyond their HP, which FFX rewards.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bOverkilled = false;

    // Who defeated them, or -1. Someone who falls to poison defeated themselves.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 DefeatedBy = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Hp = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MaxHp = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Mp = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MaxMp = 0;

    // How far the overdrive gauge is, of Max Overdrive.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Overdrive = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MaxOverdrive = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Strength = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Defense = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Magic = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MagicDefense = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Agility = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Luck = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Evasion = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Accuracy = 0;

    // The elements their weapon adds to a strike.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> StrikeElements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> AbsorbedElements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> NullifiedElements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> HalvedElements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> WeakToElements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXCurrentStatus> Statuses;

    // Bot: Its model's slot in FFX's actor array, INDEX_NONE without a model.
    int32 ActorSlot = INDEX_NONE;

    bool operator==(const FFFXCombatant& Other) const = default;
};

// One hit on someone in the fight. An attack that strikes several times makes several.
USTRUCT(BlueprintType)
struct FFFXHit
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Target = INDEX_NONE;

    // -1 for poison and regen.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Attacker = INDEX_NONE;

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
    int32 Attacker = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXCommand Command;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<int32> Targets;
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

// A spell FFX is playing.
USTRUCT(BlueprintType)
struct FFFXSpellCast
{
    GENERATED_BODY()

    // FFX's number for the spell's visuals, by which a stand-in replaces it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MagicId = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXSpellPhase Phase = EFFXSpellPhase::Start;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Caster = INDEX_NONE;

    // Which of its caster's casts this is.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 CastNumber = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<int32> Targets;

    // Every hit it has made so far, oldest first.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXHit> Hits;
};

// An effect FFX is playing in battle, on one character: a strike's flash, a weapon's trail, a status's glow.
USTRUCT(BlueprintType)
struct FFFXBattleEffect
{
    GENERATED_BODY()

    // Its number for as long as it plays.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Instance = 0;

    // The model whose effect it is, e.g. "chr/mon/m009", or "battle common".
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Source;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXBattleEffectRole Role = EFFXBattleEffectRole::Number;

    // Its number among its source's.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 EffNo = 0;

    // Who it plays on.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 DrawnOn = INDEX_NONE;

    // FFX can play one effect on several characters, such as a copy on each target: which of them this is, from 0, and how many
    // there are so far.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Copy = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 CopyCount = 1;

    // Whose action it is part of, or -1.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Attacker = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<int32> Targets;

    // Every hit it has made so far, oldest first.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXHit> Hits;

    // Whether FFX has stretched a weapon trail's ribbon; then the ends of its newest part, on FFX's own weapon.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasTrail = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector TrailStart = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector TrailEnd = FVector::ZeroVector;

    // A channel can go over 1.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FLinearColor TrailColour = FLinearColor::White;

    // Bot: Source as FFX numbers it.
    uint16 SourceId = 0;
};
