using System.Collections.Generic;

namespace FfxUe5;

// Bot: The channel ffx.party: characters by FFX's ids, the 7 of the party, Seymour and the aeons. While a battle has fighters,
// its own values, as the save gets them only as it ends.
internal readonly record struct PartyRecord(List<int> FrontLine, List<int> Reserves, MemberRecord[] Characters);

// Bot: Ap counts towards the next sphere level.
internal readonly record struct MemberRecord(
    int  Id,
    bool InParty,
    int  Hp,
    int  MaxHp,
    int  Mp,
    int  MaxMp,
    StatsRecord Stats,
    int  OverdriveCharge,
    int  FullOverdriveCharge,
    FfxOverdriveMode OverdriveMode,
    int  Ap,
    int  SphereLevels,
    int  SphereLevelsSpent,
    int  Kills);

// Bot: With gear and, in a battle, with what it has done to them.
internal readonly record struct StatsRecord(
    int Strength,
    int Defense,
    int Magic,
    int MagicDefense,
    int Agility,
    int Luck,
    int Evasion,
    int Accuracy);

// Bot: The channel ffx.party.abilities.
internal readonly record struct AbilitiesRecord(LearnedRecord[] Characters);

internal readonly record struct LearnedRecord(int Id, List<int> Commands, FfxOverdriveMode[] OverdriveModes);

// Bot: The channel ffx.party.models: the models each can have, by FFX's ids for both.
internal readonly record struct ModelsRecord(MemberModelsRecord[] Characters);

internal readonly record struct MemberModelsRecord(int Id, int[] Models);

// Bot: Each is its bit in FFX's OverdriveModeFlags.
internal enum FfxOverdriveMode : byte
{
    Warrior, Comrade, Stoic, Healer, Tactician, Victim, Dancer, Avenger, Slayer, Hero, Rook, Victor, Coward, Ally, Sufferer, Daredevil, Loner,
    AeonsOnly = 19,
}
