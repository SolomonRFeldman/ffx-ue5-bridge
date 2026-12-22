using System.Numerics;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;

namespace FfxUe5;

[System.Flags]
internal enum ActorPlacementFlags : byte
{
    None     = 0,
    Enabled  = 1 << 0,
    Drawn    = 1 << 1,
    Attached = 1 << 2,
    // Bot: FFX ran the actor's cloth (ActorClothRuns).
    ClothRuns = 1 << 3,
    // Bot: FFX runs cloth by its battle rules (FUN_00780c90: a battle runs or is queued).
    ClothInBattle = 1 << 4,
    // Bot: The actor's cloth rests on the ground at its feet, as FUN_00824800 sets for a few motions and rooms.
    ClothOnFloor = 1 << 5,
}

// Bot: One actor's placement as FFX hands it to Phyre, mirrored by the plugin's FFXActorPlacementChannel.h. An attached
// actor (a weapon in a hand) also names the slot and model point it rides, and what FFX resolved that point to: a joint
// of the holder's model and an offset in that joint's space, in model units. Look is the model's battle look.
[StructLayout(LayoutKind.Sequential, Pack = 1)]
internal struct ActorPlacement
{
    public const int Size = 84 + ActorModelLook.Size;

    public ushort              ModelId;
    public ActorPlacementFlags Flags;
    public byte                AttachedToPoint;
    public ushort              AttachedToSlot;
    public Matrix4x4           RenderMatrix;
    public short               AttachedToJoint;
    public Vector3             AttachedOffset;
    public ActorModelLook      Look;
}

// Bot: Reads placements as FFX's character pass (FUN_0082fe00) builds them: the matrix at +0x1D0 scaled
// by 1000, then taken to render space. Drawn mirrors that pass's gate: enabled, +0x180 clear,
// +0x198 bit 5 clear, non-zero transparency, a graphic instance at +0x830.
internal static unsafe class ActorPlacementReader
{
    private const int RenderMatrixOffset    = 0x1D0;
    private const int HiddenOffset          = 0x180;
    private const int StateFlagsOffset      = 0x198;
    private const int GraphicInstanceOffset = 0x830;
    private const int ClothFlagsOffset      = 0x820;
    // Bot: What FUN_00832630 resolved an attached actor's point to (FUN_00833a70): the owner's joint, and the offset
    // from it in the joint's space, a translation.
    private const int AttachJointOffset     = 0x1A0;
    private const int AttachOffsetOffset    = 0x1A4;

    private const byte  StateSkipsRender = 0x20;
    private const byte  ClothRestsOnFloor = 0x08;
    private const float ModelScale       = 1000.0f;

    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate int d_InBattle();

    private static readonly CachedCall<d_InBattle> _inBattle = CachedCall<d_InBattle>.InFfx(0x380C90);

    public static nint GraphicInstance(int slot) => *(nint*)((byte*)ActorArray.Address(slot) + GraphicInstanceOffset);

    public static ActorPlacement Read(int slot, ActorModelLooks looks, ActorClothRuns cloth)
    {
        byte*  actor = (byte*)ActorArray.Address(slot);
        Actor* typed = (Actor*)actor;
        nint   model = GraphicInstance(slot);

        bool enabled = ActorArray.IsEnabled(slot);
        bool drawn   = enabled
                    && actor[HiddenOffset] == 0
                    && (actor[StateFlagsOffset] & StateSkipsRender) == 0
                    && typed->chr_transparency_vec.current != 0.0f
                    && model != 0;

        bool attached = ActorAttachments.TryGet(actor, out byte* owner, out int point);

        return new ActorPlacement
        {
            ModelId         = typed->chr_id,
            Flags           = (enabled ? ActorPlacementFlags.Enabled : 0) | (drawn ? ActorPlacementFlags.Drawn : 0)
                            | (attached ? ActorPlacementFlags.Attached : 0)
                            | (cloth.Ran((nint)actor) ? ActorPlacementFlags.ClothRuns : 0)
                            | (_inBattle.Function() != 0 ? ActorPlacementFlags.ClothInBattle : 0)
                            | ((actor[ClothFlagsOffset] & ClothRestsOnFloor) != 0 ? ActorPlacementFlags.ClothOnFloor : 0),
            AttachedToPoint = attached ? (byte)point : (byte)0,
            AttachedToSlot  = attached ? (ushort)ActorArray.SlotOf((nint)owner) : (ushort)0,
            RenderMatrix    = ReadRenderMatrix(actor),
            AttachedToJoint = attached ? (short)*(int*)(actor + AttachJointOffset) : (short)-1,
            AttachedOffset  = attached ? *(Vector3*)(actor + AttachOffsetOffset) : Vector3.Zero,
            Look            = model != 0 ? looks.For(model) : ActorModelLook.Neutral,
        };
    }

    public static Matrix4x4 ReadRenderMatrix(byte* actor)
    {
        Matrix4x4 scaled = Matrix4x4.CreateScale(ModelScale) * *(Matrix4x4*)(actor + RenderMatrixOffset);
        return RenderSpace.FromField(scaled);
    }
}
