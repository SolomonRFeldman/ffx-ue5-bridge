#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXElement.h"
#include "FFXTableTypes.generated.h"

// Bot: Numbered as the mod's FfxStatus.
UENUM(BlueprintType)
enum class EFFXStatus : uint8
{
    Death,
    Zombie,
    Petrification,
    Poison,
    PowerBreak,
    MagicBreak,
    ArmorBreak,
    MentalBreak,
    Confusion,
    Berserk,
    Provoke,
    Threaten,
    Sleep,
    Silence,
    Darkness,
    Shell,
    Protect,
    Reflect,
    NulTide,
    NulBlaze,
    NulShock,
    NulFrost,
    Regen,
    Haste,
    Slow,
    Scan,
    DistillPower,
    DistillMana,
    DistillSpeed,
    DistillMove,
    DistillAbility,
    Shield,
    Boost,
    Eject,
    AutoLife,
    Curse,
    Defend,
    Guard,
    Sentinel,
    Doom
};

// Bot: Numbered as the mod's FfxStat.
UENUM(BlueprintType)
enum class EFFXStat : uint8
{
    Strength,
    Defense,
    Magic,
    MagicDefense,
    Agility,
    Luck,
    Evasion,
    Accuracy,
    Hp,
    Mp,
    StrengthBonus,
    MagicBonus,
    DefenseBonus,
    MagicDefenseBonus
};

// Bot: What a gear ability does besides elements, statuses and stats. Numbered as the mod's FfxGearTrait.
UENUM(BlueprintType)
enum class EFFXGearTrait : uint8
{
    Sensor,
    FirstStrike,
    Initiative,
    CounterAttack,
    EvadeAndCounter,
    MagicCounter,
    MagicBooster,
    Alchemy,
    AutoPotion,
    AutoMed,
    AutoPhoenix,
    Piercing,
    HalfMpCost,
    OneMpCost,
    DoubleOverdrive,
    TripleOverdrive,
    SosOverdrive,
    OverdriveToAp,
    DoubleAp,
    TripleAp,
    NoAp,
    Pickpocket,
    MasterThief,
    BreakHpLimit,
    BreakMpLimit,
    BreakDamageLimit,
    Gillionaire,
    HpStroll,
    MpStroll,
    NoEncounters,
    Capture
};

// A status given, taken away or resisted.
USTRUCT(BlueprintType)
struct FFFXStatusEffect
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXStatus Status = EFFXStatus::Death;

    // FFX's percentage; over 100 gets past resistance, or as resistance, holds against anything less.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Chance = 0;

    // How many turns it stays; 0 when that has no count.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Turns = 0;
};

// What using a command or an item does.
USTRUCT(BlueprintType)
struct FFFXActionEffect
{
    GENERATED_BODY()

    // FFX's own number for its strength, not the damage it does.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Power = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 HitCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> Elements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bPhysical = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bMagical = false;

    // It restores rather than damages.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHeals = false;

    // It takes its statuses away rather than giving them.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bRemovesStatuses = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXStatusEffect> Statuses;
};

// Something a fighter can do in battle: the party's commands, spells and overdrives, and the monsters' own.
USTRUCT(BlueprintType)
struct FFFXCommand
{
    GENERATED_BODY()

    // FFX's own number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Description;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MpCost = 0;

    // How much of the overdrive gauge it takes.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 OverdriveCost = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXActionEffect Effect;
};

// An item the party can carry.
USTRUCT(BlueprintType)
struct FFFXItem
{
    GENERATED_BODY()

    // FFX's own number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Description;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bUsableInBattle = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bUsableOutsideBattle = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXActionEffect Effect;
};

// A thing the party has or hasn't, such as an Al Bhed primer.
USTRUCT(BlueprintType)
struct FFFXKeyItem
{
    GENERATED_BODY()

    // FFX's own number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Description;
};

// An ability a weapon or a piece of armour can have.
USTRUCT(BlueprintType)
struct FFFXGearAbility
{
    GENERATED_BODY()

    // FFX's own number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Description;

    // It works only while its wearer's HP is low.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bSos = false;

    // Its wearer attacks with these.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> StrikeElements;

    // Damage of these heals its wearer.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> AbsorbedElements;

    // Damage of these does nothing to its wearer.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> NullifiedElements;

    // Damage of these is halved.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> HalvedElements;

    // Damage of these is greater.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> WeakToElements;

    // Its wearer's attacks can give these.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXStatusEffect> InflictedStatuses;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXStatusEffect> ResistedStatuses;

    // Its wearer always has these in battle.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXStatus> AutoStatuses;

    // What each of Increased Stats gains, in percent.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 StatIncrease = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXStat> IncreasedStats;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXGearTrait> Traits;
};

// A monster as it is at the start of any battle.
USTRUCT(BlueprintType)
struct FFFXMonster
{
    GENERATED_BODY()

    // FFX's own number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;

    // What a weapon with Sensor shows of it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString SensorText;

    // What Scan shows of it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString ScanText;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Hp = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Mp = 0;

    // A last hit that does at least this much is an overkill.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 OverkillDamage = 0;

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

    // Damage of these heals it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> AbsorbedElements;

    // Damage of these does nothing to it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> NullifiedElements;

    // Damage of these is halved.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> HalvedElements;

    // Damage of these is greater.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXElement> WeakToElements;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXStatusEffect> ResistedStatuses;

    // It always has these.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<EFFXStatus> AutoStatuses;
};

// Someone who fights for the party.
USTRUCT(BlueprintType)
struct FFFXCharacter
{
    GENERATED_BODY()

    // FFX's own number for them: 0-6 the party, 7 Seymour, 8-17 the aeons.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    // The player's name for them, or FFX's own in the game's language.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Name;
};
