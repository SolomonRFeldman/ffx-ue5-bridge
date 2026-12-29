using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: How far FUN_00832e10 walks an actor each update, in field units. A hidden actor keeps the speed it had, but FFX leaves it
// where it is unless +0x181 says it walks on.
internal static unsafe class ActorSpeed
{
    private const float UnitsPerSpeed = 0.05f;
    private const int   HiddenOffset  = 0x180;
    private const byte  HiddenMask    = 0x13;
    private const int   WalksHidden   = 0x181;

    public static float Read(byte* actor)
    {
        bool walks = (actor[HiddenOffset] & HiddenMask) == 0 || actor[WalksHidden] != 0;
        return walks ? ((Actor*)actor)->chr_speed * UnitsPerSpeed : 0.0f;
    }
}
