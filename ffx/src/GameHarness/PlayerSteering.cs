using System;
using System.Numerics;

namespace FfxUe5;

// Bot: Walks the player toward a ground point by re-aiming the left stick every tick through the camera's
// current stick axes, so camera cuts and swings don't throw the walk off.
internal sealed class PlayerSteering(PadScript pad)
{
    // Bot: Field units; a run covers about 2 per tick, so arrival stops within a tick or two of the point.
    private const float ArrivalRadius = 4.0f;

    // Bot: Re-held every tick, so the pad's own countdown never runs out mid-walk.
    private const uint HoldTicksPerAim = 2;

    private Vector2 _target;
    private uint    _ticksLeft;

    public SteerState State { get; private set; }

    public void Start(Vector2 target, uint maxTicks)
    {
        _target    = target;
        _ticksLeft = maxTicks;
        State      = SteerState.Steering;
    }

    public void Stop()
    {
        if (State == SteerState.Steering) State = SteerState.Idle;
    }

    public void Tick()
    {
        if (State != SteerState.Steering) return;

        PlayerPose? pose = PlayerPoseSource.Read();
        if (pose is null)
        {
            Finish(SteerState.NoPlayer);
            return;
        }

        Vector2 toTarget = _target - new Vector2(pose.Value.Position.X, pose.Value.Position.Z);
        if (toTarget.Length() <= ArrivalRadius)
        {
            Finish(SteerState.Arrived);
            return;
        }
        if (_ticksLeft-- == 0)
        {
            Finish(SteerState.TimedOut);
            return;
        }

        Vector2 stick = PlayerPoseSource.ReadStickAxes().Toward(Vector2.Normalize(toTarget));
        if (!float.IsFinite(stick.X) || !float.IsFinite(stick.Y))
        {
            Finish(SteerState.NoCamera);
            return;
        }
        pad.Hold(PadState.Neutral with { LeftX = Deflection(stick.X), LeftY = Deflection(-stick.Y) }, HoldTicksPerAim);
    }

    private void Finish(SteerState state)
    {
        State = state;
        pad.Release();
    }

    private static float Deflection(float axis) => Math.Clamp(axis, -1f, 1f);
}
