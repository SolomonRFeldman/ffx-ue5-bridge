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

// Which of the abilities a command is among, as FFX's menus sort them.
// Bot: Numbered as the mod's FfxCommandCategory.
UENUM(BlueprintType)
enum class EFFXCommandCategory : uint8
{
    // No ability, such as Attack, Item or what a monster does.
    None,
    Skill,
    Special,
    WhiteMagic,
    BlackMagic,
    // An aeon's own, such as Sonic Wings.
    SpecialAttack,
    Overdrive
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

// Bot: What a gear ability does besides elements, statuses and stats. Numbered as the mod's FfxGearAbilityEffect.
UENUM(BlueprintType)
enum class EFFXGearAbilityEffect : uint8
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
