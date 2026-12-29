using System.Numerics;

using Fahrenheit.FFX;

using SharedCall = Fahrenheit.FhCall;

namespace FfxUe5;

// Bot: The channel ffx.actors, which the plugin reads as FFXActorRecords.h's structs: every slot of FFX's actor array, and which of
// its arrays that is, by ActorArray.Number.
internal readonly record struct ActorPlacements(int ArrayNumber, ActorPlacement[] Actors);

// Bot: One actor's placement as FFX hands it to Phyre. An attached actor (a weapon in a hand) also names the slot and model
// point it rides, and what FFX resolved that point to: a joint of the holder's model and an offset in that joint's space,
// in model units. Look is the model's battle look, and Speed how far FFX walks the actor each update in field units. Swims:
// FFX moves it as a swimmer.
internal readonly record struct ActorPlacement(
    ushort         ModelId,
    bool           Enabled,
    bool           Drawn,
    ActorCloth     Cloth,
    RowMatrix      RenderMatrix,
    int            AttachedToSlot, // Bot: -1 when attached to none
    byte           AttachedToPoint,
    int            AttachedToJoint,
    Vector3        AttachedOffset,
    ActorModelLook Look,
    float          Speed,
    bool           Swims,
    ActorGaze      Gaze);

// Bot: Runs: FFX ran the actor's cloth (ActorClothRuns). InBattle: by its battle rules (FUN_00780c90: a battle runs or is
// queued). OnFloor: the cloth rests on the ground at the actor's feet, as FUN_00824800 sets for a few motions and rooms.
internal readonly record struct ActorCloth(bool Runs, bool InBattle, bool OnFloor);

// Bot: A row-vector matrix by the names Unreal's FMatrix gives its rows.
internal readonly record struct RowMatrix(Vector4 XPlane, Vector4 YPlane, Vector4 ZPlane, Vector4 WPlane)
{
    public static RowMatrix From(in Matrix4x4 matrix) => new(
        new Vector4(matrix.M11, matrix.M12, matrix.M13, matrix.M14), new Vector4(matrix.M21, matrix.M22, matrix.M23, matrix.M24),
        new Vector4(matrix.M31, matrix.M32, matrix.M33, matrix.M34), new Vector4(matrix.M41, matrix.M42, matrix.M43, matrix.M44));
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

    // Bot: chr_motion_type, which a room's script sets as an actor goes into or out of water: FUN_00832e10 then moves it by FUN_00835d30,
    // with its swimming motions.
    private const byte  SwimmingMotionType = 2;

    private const byte  StateSkipsRender = 0x20;
    private const byte  ClothRestsOnFloor = 0x08;
    private const float ModelScale       = 1000.0f;

    private static readonly CachedCall<SharedCall.d_MsBattleCheck> _inBattle = new(() => SharedCall.MsBattleCheck);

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

        return new ActorPlacement(
            ModelId:         typed->chr_id,
            Enabled:         enabled,
            Drawn:           drawn,
            Cloth:           new ActorCloth(cloth.Ran((nint)actor), _inBattle.Function() != 0, (actor[ClothFlagsOffset] & ClothRestsOnFloor) != 0),
            RenderMatrix:    RowMatrix.From(ReadRenderMatrix(actor)),
            AttachedToSlot:  attached ? ActorArray.SlotOf((nint)owner) : -1,
            AttachedToPoint: attached ? (byte)point : (byte)0,
            AttachedToJoint: attached ? *(int*)(actor + AttachJointOffset) : -1,
            AttachedOffset:  attached ? *(Vector3*)(actor + AttachOffsetOffset) : Vector3.Zero,
            Look:            model != 0 ? looks.For(model) : ActorModelLook.Neutral,
            Speed:           ActorSpeed.Read(actor),
            Swims:           typed->chr_motion_type == SwimmingMotionType,
            Gaze:            enabled ? ActorGazeReader.Read(actor) : ActorGaze.None);
    }

    public static Matrix4x4 ReadRenderMatrix(byte* actor)
    {
        Matrix4x4 scaled = Matrix4x4.CreateScale(ModelScale) * *(Matrix4x4*)(actor + RenderMatrixOffset);
        return RenderSpace.FromField(scaled);
    }
}
