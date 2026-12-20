namespace FfxUe5;

// Bot: Whether a script has an actor talking, the flag FFX's babble (FUN_008344f0) flaps its jaw by.
internal static class ActorTalking
{
    private const int TalkingOffset = 0x4D4;

    public static unsafe bool Of(nint actor) => *(byte*)(actor + TalkingOffset) != 0;
}
