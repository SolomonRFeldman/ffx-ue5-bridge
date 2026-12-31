namespace FfxUe5;

// Bot: A party member's or a monster's.
internal readonly record struct StatsRecord(
    int Strength,
    int Defense,
    int Magic,
    int MagicDefense,
    int Agility,
    int Luck,
    int Evasion,
    int Accuracy);
