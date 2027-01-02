using System.Collections.Generic;

namespace FfxUe5;

// Bot: The channels ffx.tables.*: one of FFX's tables, whole.
internal readonly record struct FfxTable<TRow>(List<TRow> Rows) where TRow : struct;

// Bot: What using a command or an item does. Cleanse: it takes the statuses away rather than giving them.
internal readonly record struct ActionEffect(
    int  Power,
    int  HitCount,
    FfxElement[] Elements,
    bool Physical,
    bool Magical,
    bool Heal,
    bool Cleanse,
    List<StatusEffect> Statuses);

internal readonly record struct CommandRow(
    int Id, string Name, string Description, FfxCommandCategory Category, int MpCost, ActionEffect Effect);

internal readonly record struct ItemRow(int Id, string Name, string Description, bool UsableInBattle, bool UsableOutsideBattle, ActionEffect Effect);

internal readonly record struct KeyItemRow(int Id, string Name, string Description);

// Bot: SOS: it works only while its wearer's HP is low. StatIncrease is what each of IncreasedStats gains, in percent.
internal readonly record struct GearAbilityRow(
    int    Id,
    string Name,
    string Description,
    bool   Sos,
    FfxElement[] StrikeElements,
    FfxElement[] AbsorbedElements,
    FfxElement[] NullifiedElements,
    FfxElement[] ResistedElements,
    FfxElement[] WeakToElements,
    List<StatusEffect> InflictedStatuses,
    List<StatusEffect> ResistedStatuses,
    FfxStatus[] AutoStatuses,
    int StatIncrease,
    FfxStat[] IncreasedStats,
    FfxGearAbilityEffect[] Effects);

// Bot: A last hit that does at least OverkillThreshold is an overkill.
internal readonly record struct MonsterRow(
    int    Id,
    string Name,
    string SensorText,
    string ScanText,
    int Hp,
    int Mp,
    int OverkillThreshold,
    StatsRecord Stats,
    FfxElement[] AbsorbedElements,
    FfxElement[] NullifiedElements,
    FfxElement[] ResistedElements,
    FfxElement[] WeakToElements,
    List<StatusEffect> ResistedStatuses,
    FfxStatus[] AutoStatuses);

// Bot: OverdriveName is their set's, such as Swordplay. Empty for an aeon.
internal readonly record struct CharacterRow(int Id, string Name, string OverdriveName);

// Bot: What FFX's menus list an ability under. None: a command they don't, such as Attack.
internal enum FfxCommandCategory : byte { None, Skill, Special, WhiteMagic, BlackMagic, SpecialAttack, Overdrive }

// Bot: StatIncreaseFlags's bits.
internal enum FfxStat : byte
{
    Strength, Defense, Magic, MagicDefense, Agility, Luck, Evasion, Accuracy, Hp, Mp, StrengthBonus, MagicBonus, DefenseBonus, MagicDefenseBonus,
}

// Bot: AutoAbilityEffectsMap's, the gear abilities that change a rule rather than a number.
internal enum FfxGearAbilityEffect : byte
{
    Sensor, FirstStrike, Initiative, CounterAttack, EvadeAndCounter, MagicCounter, MagicBooster, Alchemy, AutoPotion, AutoMed, AutoPhoenix,
    Piercing, HalfMpCost, OneMpCost, DoubleOverdrive, TripleOverdrive, SosOverdrive, OverdriveToAp, DoubleAp, TripleAp, NoAp, Pickpocket,
    MasterThief, BreakHpLimit, BreakMpLimit, BreakDamageLimit, Gillionaire, HpStroll, MpStroll, NoEncounters, Capture,
}
