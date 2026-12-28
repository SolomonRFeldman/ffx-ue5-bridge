namespace FfxUe5;

// Bot: The channel ffx.pause, which the plugin's UFFXSessionSubsystem sets: whether UE5 asks for a pause. EndCount
// goes up each time it asks FFX to end its own pause.
internal readonly record struct PauseRequest(bool Paused, uint EndCount);
