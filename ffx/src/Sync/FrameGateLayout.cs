namespace FfxUe5;

// Bot: Wire layout of FFX_UE5_FrameGate, compiled into both the mod and ffx-game-harness, so it holds no Fahrenheit types;
// mirrored by the plugin's FFXFrameGateLayout.h. UE5 releases ticks and FFX consumes them, each side keeping a heartbeat
// so the other stops waiting on it once it's gone. A fresh FFX holding at its first frame publishes its hold's
// generation, and ffx-game-harness or an editor tool ends the hold by writing that generation back.
internal static class FrameGateLayout
{
    public const string MmfName          = "FFX_UE5_FrameGate";
    public const string ReleaseEventName = "FFX_UE5_FrameGate_Release";
    public const int    Size             = 76;

    public const int OffReleased        = 4;
    public const int OffConsumed        = 8;
    public const int OffCadence         = 12;
    public const int OffUeHeartbeat     = 16;
    public const int OffFfxHeartbeat    = 20;
    public const int OffHeldMirrorVersion = 24;
    public const int OffHeldMirrorCount   = 28;
    public const int OffHeldMirrorFrames  = 32;
    public const int OffBootHold        = 64; // Bot: the holding FFX's generation, 0 while none holds
    public const int OffBootHoldRelease = 68;
    public const int OffFfxSession      = 72; // Bot: which FFX runs, so UE5 never waits for a frame the last one didn't finish

    public const int HeldMirrorFrameCapacity = 8;

    public const uint HeartbeatStaleMilliseconds = 250;
}
