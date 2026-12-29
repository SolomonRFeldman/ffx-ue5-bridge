using System.Numerics;
using System.Runtime.InteropServices;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: What an actor's head turns to look at, in render space, and that actor's slot when it is one.
internal readonly record struct ActorGaze(bool Looks, Vector3 At, int ActorSlot)
{
    public static readonly ActorGaze None = new(false, Vector3.Zero, -1);
}

// Bot: Reads what FUN_008348d0 turns an actor's head to each update, by the mode at actor+0x40d and its target at +0x4c0. Mode 4
// turns the head by angles, to nothing in particular.
internal static unsafe class ActorGazeReader
{
    private const int ModeOffset   = 0x40D;
    private const int TargetOffset = 0x4C0;

    private const byte AtFieldCamera = 1;
    private const byte AtActor       = 2;
    private const byte AtPoint       = 3;

    // Bot: Where FUN_0083f260 takes the field camera's place from.
    private const nint FieldCameraRva = 0x84DEC0;

    private const int ModelPointRva = 0x4354F0;
    private const int HeadPivot     = 9;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate void d_ModelPoint(byte* actor, int point, Vector4* position);

    private static readonly CachedCall<d_ModelPoint> ModelPoint = CachedCall<d_ModelPoint>.InFfx(ModelPointRva);

    public static ActorGaze Read(byte* actor)
    {
        if (((Actor*)actor)->chr_neck_mot_target_pct <= 0.0f) return ActorGaze.None;

        return actor[ModeOffset] switch
        {
            AtFieldCamera => new ActorGaze(true, RenderSpace.FromField(FhUtil.get_at<Vector4>(FieldCameraRva)), -1),
            AtActor       => ReadLookedAtActor(*(nint*)(actor + TargetOffset)),
            AtPoint       => new ActorGaze(true, RenderSpace.FromField(*(Vector4*)(actor + TargetOffset)), -1),
            _             => ActorGaze.None,
        };
    }

    private static ActorGaze ReadLookedAtActor(nint target)
    {
        if (!ActorArray.Holds(target)) return ActorGaze.None;

        int slot = ActorArray.SlotOf(target);
        if (!ActorArray.IsEnabled(slot)) return ActorGaze.None;

        // Bot: FUN_008354f0 reads the actor alone, so one without its model yet is safe: it gives the actor's place.
        Vector4 head;
        ModelPoint.Function((byte*)target, HeadPivot, &head);
        return new ActorGaze(true, RenderSpace.FromField(head), slot);
    }
}
