namespace FfxUe5;

// Bot: The channel ffx.audio-levels, which the plugin's FFXAudioLevelsSubsystem sets: FFX's Music, Voice and SFX levels in
// percent.
internal readonly record struct AudioLevels(int Music, int Voice, int Sfx);
