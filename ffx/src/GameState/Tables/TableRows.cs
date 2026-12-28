using System.Collections.Generic;

namespace FfxUe5;

// Bot: The channels ffx.tables.*: one of FFX's tables, whole.
internal readonly record struct FfxTable<TRow>(List<TRow> Rows) where TRow : struct;

// Bot: What using a command or an item does. RemovesStatuses: it takes the statuses away rather than giving them.
internal readonly record struct ActionEffect(
    int  Power,
    int  HitCount,
    FfxElement[] Elements,
    bool Physical,
    bool Magical,
    bool Heals,
    bool RemovesStatuses,
    List<StatusEffect> Statuses);

internal readonly record struct CommandRow(int Id, string Name, string Description, int MpCost, int OverdriveCost, ActionEffect Effect);

internal readonly record struct ItemRow(int Id, string Name, string Description, bool UsableInBattle, bool UsableOutsideBattle, int BasePrice, ActionEffect Effect);

// Bot: SOS: it works only while its wearer's HP is low. StatIncrease is what each of IncreasedStats gains, in percent.
internal readonly record struct GearAbilityRow(
    int    Id,
    string Name,
    string Description,
    int    BasePrice,
    bool   Sos,
    FfxElement[] StrikeElements,
    FfxElement[] AbsorbedElements,
    FfxElement[] NullifiedElements,
    FfxElement[] HalvedElements,
    FfxElement[] WeakToElements,
    List<StatusEffect> InflictedStatuses,
    List<StatusEffect> ResistedStatuses,
    FfxStatus[] AutoStatuses,
    int StatIncrease,
    FfxStat[] IncreasedStats,
    FfxGearTrait[] Traits);

// Bot: A last hit that does at least OverkillDamage is an overkill.
internal readonly record struct MonsterRow(
    int    Id,
    string Name,
    string SensorText,
    string ScanText,
    int Hp,
    int Mp,
    int OverkillDamage,
    int Strength,
    int Defense,
    int Magic,
    int MagicDefense,
    int Agility,
    int Luck,
    int Evasion,
    int Accuracy,
    FfxElement[] AbsorbedElements,
    FfxElement[] NullifiedElements,
    FfxElement[] HalvedElements,
    FfxElement[] WeakToElements,
    List<StatusEffect> ResistedStatuses,
    FfxStatus[] AutoStatuses);

internal readonly record struct CharacterRow(int Id, string Name);

// Bot: Amount is what each of Stats gains. CommandId is what it teaches, 0 when nothing.
internal readonly record struct SphereNodeKindRow(int Id, string Name, string Description, int Amount, FfxStat[] Stats, int CommandId);

// Bot: StatIncreaseFlags's bits.
internal enum FfxStat : byte
{
    Strength, Defense, Magic, MagicDefense, Agility, Luck, Evasion, Accuracy, Hp, Mp, StrengthBonus, MagicBonus, DefenseBonus, MagicDefenseBonus,
}

// Bot: AutoAbilityEffectsMap's, the gear abilities that change a rule rather than a number.
internal enum FfxGearTrait : byte
{
    Sensor, FirstStrike, Initiative, CounterAttack, EvadeAndCounter, MagicCounter, MagicBooster, Alchemy, AutoPotion, AutoMed, AutoPhoenix,
    Piercing, HalfMpCost, OneMpCost, DoubleOverdrive, TripleOverdrive, SosOverdrive, OverdriveToAp, DoubleAp, TripleAp, NoAp, Pickpocket,
    MasterThief, BreakHpLimit, BreakMpLimit, BreakDamageLimit, Gillionaire, HpStroll, MpStroll, NoEncounters, Capture,
}
