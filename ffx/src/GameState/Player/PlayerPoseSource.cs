using System;
using System.Numerics;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

/// <summary>Bot: Where the player stands in FFX's field units (y is down), which way they face, and the walkmesh triangle under them.</summary>
internal readonly record struct PlayerPose(Vector3 Position, float Facing, short Triangle);

/// <summary>Bot: The ground-plane axes the left stick moves the player along: stick up walks Forward, stick right walks Right.</summary>
internal readonly record struct StickAxes(Vector2 Right, Vector2 Forward)
{
    public float ForwardYaw => MathF.Atan2(Forward.Y, Forward.X);

    // Bot: The stick deflection, unit length, that walks along direction (x, z).
    public Vector2 Toward(Vector2 direction)
    {
        float det = Right.X * Forward.Y - Forward.X * Right.Y;
        var stick = new Vector2(
            (direction.X * Forward.Y - Forward.X * direction.Y) / det,
            (Right.X * direction.Y - direction.X * Right.Y) / det);
        return Vector2.Normalize(stick);
    }
}

// Bot: Reads the player-controlled actor and the field camera's stick axes.
internal static unsafe class PlayerPoseSource
{
    // Bot: DAT_01300788, the actor FUN_0082d860 names as the player; the walkmesh passability check (FUN_0083e4e0) compares against it.
    private const nint OffsetPlayerActor = 0xF00788;

    // Bot: The field camera's view matrix, row-vector convention. Live-verified: the stick walks along its
    // x column (right) and z column (forward) projected onto the ground plane.
    private const nint OffsetCameraView = 0x1F11440;

    // Bot: The walkmesh triangle FUN_0083d960 tracks the actor on; -1 off the mesh.
    private const int OffsetTriangle = 0x824;

    public static PlayerPose? Read()
    {
        // Bot: FFX unsets the pointer as it frees that actor (FUN_008266f0), so a set one is in the array.
        Actor* player = (Actor*)FhUtil.get_at<nint>(OffsetPlayerActor);
        if (!ActorArray.Holds((nint)player)) return null;

        return new PlayerPose(
            new Vector3(player->chr_pos_vec.X, player->chr_pos_vec.Y, player->chr_pos_vec.Z),
            player->chr_rotation_rad,
            *(short*)((byte*)player + OffsetTriangle));
    }

    // Bot: Its slot in FFX's actor array, while it is in use.
    public static int? ReadSlot()
    {
        nint player = FhUtil.get_at<nint>(OffsetPlayerActor);
        if (!ActorArray.Holds(player)) return null;

        int slot = ActorArray.SlotOf(player);
        return ActorArray.IsEnabled(slot) ? slot : null;
    }

    public static StickAxes ReadStickAxes()
    {
        Matrix4x4 view = *FhUtil.ptr_at<Matrix4x4>(OffsetCameraView);
        return new StickAxes(
            Vector2.Normalize(new Vector2(view.M11, view.M31)),
            Vector2.Normalize(new Vector2(view.M13, view.M33)));
    }
}
