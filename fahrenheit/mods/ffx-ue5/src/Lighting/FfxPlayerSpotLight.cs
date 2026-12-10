using Fahrenheit;

namespace FfxUe5;

// Bot: How lit FFX finds the spot the player stands on: the factor FUN_0082ed50 scales a character's MaterialColour by,
// 0.15 + 0.85 x the actor's spot light, which FFX eases toward each spot's own as the character moves.
internal static unsafe class FfxPlayerSpotLight
{
    // Bot: DAT_01300788, the actor FUN_0082d860 names as the player.
    private const nint PlayerActorRva = 0xF00788;
    private const int  OffSpotLight   = 0x36C;

    private const float Unlit = 0.15f;
    private const float Lit   = 0.85f;

    public static float? Read()
    {
        byte* player = (byte*)FhUtil.get_at<nint>(PlayerActorRva);
        if (player == null) return null;
        return Unlit + Lit * *(float*)(player + OffSpotLight);
    }
}
