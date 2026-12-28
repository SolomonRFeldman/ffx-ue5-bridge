namespace FfxUe5;

// Bot: The channel ffx.sound.music. Track is FFX's number for the one it has on, or NoTrack.
internal readonly record struct MusicRecord(int Track)
{
    public const int NoTrack = -1;
}

// Bot: The channel ffx.sound.effects, an event for each FFX starts. Id is FFX's number for it, Volume and Pan its own 0-127, 63 in
// the middle.
internal readonly record struct SoundEffectStarted(int Id, int Volume, int Pan);
