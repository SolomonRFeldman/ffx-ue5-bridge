using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: What FFX says about one mesh instance. Conservative: anything unreadable classifies non-static.
internal readonly record struct MeshInstanceClass
{
    public required bool IsKnown      { get; init; }
    public required bool IsActorClone { get; init; }
    public required bool IsAnimated   { get; init; }

    public bool IsStatic => IsKnown && !IsActorClone && !IsAnimated;

    public static MeshInstanceClass Unknown => new()
    {
        IsKnown      = false,
        IsActorClone = false,
        IsAnimated   = false,
    };

    // Bot: Non-static wins.
    public MeshInstanceClass MergedWith(MeshInstanceClass other) => new()
    {
        IsKnown      = IsKnown && other.IsKnown,
        IsActorClone = IsActorClone || other.IsActorClone,
        IsAnimated   = IsAnimated   || other.IsAnimated,
    };
}

// Bot: Reads the animation state Phyre records on every PMeshInstance; a pure function of its fields.
internal sealed unsafe class MeshInstanceClassifier
{
    // Bot: Field offsets from petypes.g.cs. m_currentPose, m_DObjKind, m_RotType and m_flags read zero on
    // every instance observed (skinned character included), so they are not read here.
    private const int DynamicMeshOffset  = 0x18;
    private const int AnimCountOffset    = 0x30;
    private const int MimeCountOffset    = 0x44;
    private const int ObjIdOffset        = 0x58;

    // Bot: Uninitialised heap fill. m_objID is only assigned to registered scene objects; clones -
    // which is how every skinned actor is drawn - read this instead.
    private const int UnregisteredObjId = unchecked((int)0xCDCDCDCD);

    public MeshInstanceClass Classify(nint instance)
    {
        if (!IsPlausible(instance)) return MeshInstanceClass.Unknown;

        return new MeshInstanceClass
        {
            IsKnown      = true,
            IsActorClone = ReadInt(instance, ObjIdOffset) == UnregisteredObjId,
            IsAnimated   = ReadInt(instance, AnimCountOffset) != 0
                        || ReadInt(instance, MimeCountOffset) != 0
                        || HasPointer(instance, DynamicMeshOffset),
        };
    }

    private static int ReadInt(nint instance, int offset) => *(int*)(instance + offset);

    private static bool HasPointer(nint instance, int offset) => IsPlausible(*(nint*)(instance + offset));
}
