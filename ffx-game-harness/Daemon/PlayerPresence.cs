using System;

namespace FfxGameHarness;

// Bot: Whether someone is playing the harness's game: its UE5 play session saw the player's input (any device, local or
// streamed, as UE5's Slate received it) within RecentInput. Players play through UE5; FFX's own window isn't watched.
internal sealed class PlayerPresence(Ue5FrameRateReader ue5)
{
    private static readonly TimeSpan RecentInput = TimeSpan.FromMinutes(1);

    public bool IsPlaying() => ue5.LastUserInputUtc() is { } last && DateTime.UtcNow - last < RecentInput;
}
