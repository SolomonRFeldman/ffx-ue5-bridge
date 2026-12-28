using Fahrenheit;

namespace FfxUe5;

// Bot: Whether a battle is on.
internal static class FfxBattle
{
    private static readonly CachedCall<Fahrenheit.FhCall.d_MsBattleCheck> BattleCheck = new(() => Fahrenheit.FhCall.MsBattleCheck);

    public static bool IsOn => BattleCheck.Function() != 0;
}
