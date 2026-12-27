namespace FfxUe5;

// Bot: The channel ffx.pause, which the plugin's UFFXPauseSubsystem sets: whether UE5 asks for a pause.
internal readonly record struct PauseRequest(bool Paused);

// Bot: The channel ffx.play-state: whether a game is in play, where UE5's pause keys pause rather than reaching FFX.
internal readonly record struct PlayState(bool InPlay);
