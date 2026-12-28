using System.Numerics;

using Fahrenheit.Atel;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: The shape FFX tests the player against (FUN_00866980, FUN_008684b0, FUN_00866cc0), in a worker of script types 1 to 3.
internal readonly unsafe struct Interactable(AtelBasicWorker* worker)
{
    private const byte ActorScript = 1;
    private const byte LineScript  = 2;
    private const byte BoxScript   = 3;

    private const int OffsetShape      = 0x558;
    private const int OffsetFlags      = 0x34;
    private const int OffsetMoreFlags  = 0x36;
    private const int OffsetActor      = 0x9C;
    private const int OffsetModelState = 0xAA;

    // Bot: 8641e0 and 8666e0 pass over a worker without both. The others keep an actor from being talked to.
    private const ushort Running   = 0x02 | 0x80;
    private const ushort Untouched = 0x20 | 0x200;
    private const ushort Disabled  = 0x08;
    private const byte   CanTalk   = 0x01;
    private const byte   ModelIsIn = 1;

    private float* Shape => (float*)((byte*)worker + OffsetShape);
    private ushort Flags => *(ushort*)((byte*)worker + OffsetFlags);

    public Vector3 Position => *(Vector3*)Shape;
    public float   Height   => Shape[7];
    public float   TalkHeight => Shape[11];
    public Vector3 Extent   => *(Vector3*)(Shape + 12); // Bot: a line's other end; a box's half sides, and in Y its turn
    public float   FacingCone => Shape[15];
    public float   Reach    => Shape[16];

    public bool IsActor => Script == ActorScript;
    public bool IsLine  => Script == LineScript;
    public bool IsBox   => Script == BoxScript;

    private byte Script => (byte)worker->script_header->script_type;

    public bool IsOn => worker->script_header != null && Script is ActorScript or LineScript or BoxScript
                     && (Flags & Running) == Running
                     && (worker->field_interaction_flags & CanTalk) != 0
                     && (!IsActor || (((byte*)worker)[OffsetModelState] == ModelIsIn && (Flags & Untouched) == 0 && (*(ushort*)((byte*)worker + OffsetMoreFlags) & Disabled) == 0));

    // Bot: The middle of a line.
    public Vector3 Middle => IsLine ? (Position + Extent) / 2.0f : Position;

    public int ActorSlot
    {
        get
        {
            nint actor = *(nint*)((byte*)worker + OffsetActor);
            return IsActor && actor != 0 && ActorArray.Holds(actor) ? ActorArray.SlotOf(actor) : InteractionRecord.None;
        }
    }
}
