using System.Collections.Generic;

namespace FfxUe5;

// Bot: FFX's battle, from before its level is in until its results screen closes. Ending is from when the fight is decided.
internal enum BattlePhase : byte { None, Starting, Fighting, Ending, Results }

// Bot: Numbered as FFX's BtlResultId.
internal enum BattleResult : byte { None = 0, Lost = 1, Won = 2, PartyEscaped = 3, EnemiesEscaped = 4 }

// Bot: Who catches whom off guard, numbered as Btl.ambush_state.
internal enum BattleAmbush : byte { None = 0, ByParty = 1, ByEnemies = 2 }

// Bot: The channel ffx.battle. Every number here is an FFX battle character's (chr), NoChr for none. TurnOf has the turn now,
// TurnOrder who FFX expects to follow. FrontLine is the party's places in the fight, empty ones NoChr.
internal readonly record struct BattleRecord(
    BattlePhase  Phase,
    BattleResult Result,
    BattleAmbush Ambush,
    bool         Underwater,
    string       Encounter, // Bot: ex. "bsil05_00"
    int          TurnOf,
    int[]        TurnOrder,
    int[]        FrontLine)
{
    public const int NoChr = -1;
}

// Bot: The channel ffx.battle.combatants: everyone who can take part. InFight is false for the reserves and for aeons not summoned.
internal readonly record struct CombatantsRecord(List<CombatantRecord> Combatants);

internal readonly record struct CombatantRecord(
    int    Chr,
    bool   InFight,
    string Name,
    int    ModelId,
    int    ActorSlot, // Bot: -1 without a model
    bool   Dead,
    bool   Overkilled,
    int    KilledBy,
    int    Hp,
    int    MaxHp,
    int    Mp,
    int    MaxMp,
    int    Overdrive,
    int    MaxOverdrive,
    int    Strength,
    int    Defense,
    int    Magic,
    int    MagicDefense,
    int    Agility,
    int    Luck,
    int    Evasion,
    int    Accuracy,
    FfxElement[] StrikeElements,
    FfxElement[] AbsorbedElements,
    FfxElement[] NullifiedElements,
    FfxElement[] HalvedElements,
    FfxElement[] WeakToElements,
    List<StatusRecord> Statuses);

// Bot: TurnsLeft is 0 for one that has no count.
internal readonly record struct StatusRecord(FfxStatus Status, int TurnsLeft);

// Bot: The channel ffx.battle.choice: who waits on the player, what the open list offers them and, while a target is picked, who is.
internal readonly record struct ChoiceRecord(int Chooser, List<int> Commands, List<int> Targets);

// Bot: The channel ffx.battle.rewards: what the results screen shows, empty until one opens.
internal readonly record struct RewardsRecord(int Gil, List<ApReward> Ap, List<ItemReward> Items, int KeyItem, List<GearReward> Gear);

internal readonly record struct ApReward(int Chr, int Ap);

internal readonly record struct ItemReward(int Id, int Count);

internal readonly record struct GearReward(string Name, int Owner, bool IsWeapon, int Slots, List<int> Abilities);

// Bot: The channel ffx.battle.turns: a character is given their turn.
internal readonly record struct TurnRecord(int Chr);

// Bot: The channel ffx.battle.actions: a command begins.
internal readonly record struct ActionRecord(int Attacker, int CommandId, List<int> Targets);

internal enum HitCause : byte { Command, Poison, Regen }

// Bot: Numbered as FFX's hit record has it (FUN_0078c640).
internal enum HitOutcome : byte { Landed = 0, Missed = 1, Immune = 2 }

// Bot: The channel ffx.battle.hits. Attacker and CommandId are NoChr and -1 for poison and regen. A negative amount heals.
internal readonly record struct HitRecord(
    int          Target,
    int          Attacker,
    int          CommandId,
    HitCause     Cause,
    HitOutcome   Outcome,
    FfxElement[] Elements,
    bool         Critical,
    bool         HalvedByProtect,
    bool         HalvedByShell,
    bool         DamagesHp,
    bool         DamagesMp,
    bool         DamagesCtb,
    int          HpDamage,
    int          MpDamage,
    int          CtbDamage);
