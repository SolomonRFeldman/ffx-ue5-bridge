using System;
using System.Numerics;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.Atel;

namespace FfxUe5;

// Bot: Which of the room's workers Cross would pick now, though its script may do nothing. FFX works it out only in the update it is pressed in
// (FUN_00867950), so this repeats its test.
internal sealed unsafe class PlayerReach
{
    // Bot: Of the script controller: its flags, the player's worker, and how far and where the player is.
    private const int  OffsetFlags       = 0;
    private const int  OffsetHolds       = 3;
    private const int  OffsetPlayer      = 0x0A;
    private const int  OffsetPlayerReach = 0x1F0;
    private const int  OffsetPlayerPlace = 0x218;
    private const byte PlayerMayAct      = 0x22;
    private const byte HoldMask          = 0x03;

    private const int OffsetPlayerFacing = 0x558 + 0x34;

    private const nint OffsetTalkingAllowed = 0x8526D4;
    private const int  OpenMessageRva       = 0x46C8B0;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_OpenMessage();

    // Bot: FUN_0086c8b0: 0 while no message window is open.
    private readonly CachedCall<d_OpenMessage> _openMessage = CachedCall<d_OpenMessage>.InFfx(OpenMessageRva);

    public int Find(AtelWorkerController* controller)
    {
        short player = *(short*)((byte*)controller + OffsetPlayer);
        if (player < 0 || !MayTalk((byte*)controller)) return InteractionRecord.None;

        var   place  = *(Vector3*)((byte*)controller + OffsetPlayerPlace);
        float reach  = *(float*)((byte*)controller + OffsetPlayerReach);
        float facing = *(float*)((byte*)controller->worker(player) + OffsetPlayerFacing);

        int   nearest  = InteractionRecord.None;
        float distance = float.PositiveInfinity;
        for (int id = 0; id < controller->runnable_script_count; id++)
        {
            var thing = new Interactable(controller->worker(id));
            if (!thing.IsOn || !IsClose(thing, place, thing.Reach + reach, out Vector3 point, out float ranking) || ranking >= distance) continue;
            if (!Faces(place, facing, point, thing.FacingCone)) continue;
            nearest  = id;
            distance = ranking;
        }
        return nearest;
    }

    private bool MayTalk(byte* controller)
        => (controller[OffsetFlags] & PlayerMayAct) != 0
        && (controller[OffsetHolds] & HoldMask) == 0
        && FhUtil.get_at<int>(OffsetTalkingAllowed) != 0
        && _openMessage.Function() == 0;

    // Bot: Point is what the player has to face. FFX ranks a line or a box by its reach, not by how far it is.
    private static bool IsClose(in Interactable thing, Vector3 player, float reach, out Vector3 point, out float ranking)
    {
        point   = thing.IsLine ? NearestOnLine(thing, player) : thing.Position;
        ranking = reach * reach;
        if (thing.IsBox) return IsCloseToBox(thing, player, ranking);

        Vector3 away = player - point;
        float   flat = away.X * away.X + away.Z * away.Z;
        if (thing.IsLine) return flat <= ranking && IsLevel(thing, away.Y);

        // Bot: An actor without a height is tested in all three directions.
        bool  hasHeight = thing.TalkHeight >= 0.0f;
        float squared   = hasHeight ? flat : flat + away.Y * away.Y;
        bool  close     = squared < ranking && (!hasHeight || MathF.Abs(away.Y) < thing.TalkHeight);
        ranking = squared;
        return close;
    }

    private static Vector3 NearestOnLine(in Interactable line, Vector3 player)
    {
        Vector3 along  = line.Extent - line.Position;
        float   length = along.LengthSquared();
        float   part   = length == 0.0f ? 0.0f : Vector3.Dot(player - line.Position, along) / length;
        return line.Position + along * Math.Clamp(part, 0.0f, 1.0f);
    }

    private static bool IsCloseToBox(in Interactable box, Vector3 player, float reachSquared)
    {
        Vector3 away = player - box.Position;
        (float sin, float cos) = MathF.SinCos(-box.Extent.Y);
        float x = away.X * cos - away.Z * sin;
        float z = away.X * sin + away.Z * cos;
        float outsideX = MathF.Max(MathF.Abs(x) - box.Extent.X, 0.0f);
        float outsideZ = MathF.Max(MathF.Abs(z) - box.Extent.Z, 0.0f);
        return IsLevel(box, away.Y) && outsideX * outsideX + outsideZ * outsideZ <= reachSquared;
    }

    // Bot: One without a height is as tall as the room.
    private static bool IsLevel(in Interactable area, float above) => area.Height <= 0.0f || MathF.Abs(above) <= area.Height;

    private static bool Faces(Vector3 player, float facing, Vector3 point, float cone)
        => MathF.Abs(MathF.IEEERemainder(MathF.Atan2(point.Z - player.Z, point.X - player.X) - facing, MathF.Tau)) < cone;
}
