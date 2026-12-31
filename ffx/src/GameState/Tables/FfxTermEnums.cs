namespace FfxUe5;

// Bot: Each is its bit in FFX's ElementFlags.
internal enum FfxElement : byte { Fire = 1, Ice = 2, Thunder = 4, Water = 8, Holy = 16 }

// Bot: The first 25 in StatusMap's order, the rest in StatusExtraFlags's.
internal enum FfxStatus : byte
{
    Death, Zombie, Petrification, Poison, PowerBreak, MagicBreak, ArmorBreak, MentalBreak, Confusion, Berserk, Provoke, Threaten,
    Sleep, Silence, Darkness, Shell, Protect, Reflect, NulTide, NulBlaze, NulShock, NulFrost, Regen, Haste, Slow,
    Scan, DistillPower, DistillMana, DistillSpeed, DistillMove, DistillAbility, Shield, Boost, Eject, AutoLife, Curse, Defend, Guard, Sentinel, Doom,
}

// Bot: Chance is FFX's percentage, over 100 for one that gets past resistance. Turns is 0 for one that lasts.
internal readonly record struct StatusEffect(FfxStatus Status, int Chance, int Turns);
