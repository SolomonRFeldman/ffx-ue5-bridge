namespace FfxUe5;

// Bot: The channel ffx.rumble, read by the plugin's FFXRumble: how hard FFX runs its pad's motors, each 0 to 1, and a count
// that moves each time FFX sets them, so motors it stops setting count as off.
internal readonly record struct Rumble(float Large, float Small, uint Count);
