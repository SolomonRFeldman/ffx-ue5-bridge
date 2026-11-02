using System.Numerics;
using System.Runtime.InteropServices;

using Fahrenheit.FFX;

namespace FfxUe5;

[System.Flags]
internal enum ActorPlacementFlags : byte
{
    None    = 0,
    Enabled = 1 << 0,
    Drawn   = 1 << 1,
}

// Bot: One actor's placement as FFX hands it to Phyre, mirrored by the plugin's FFXActorPlacementChannel.h.
[StructLayout(LayoutKind.Sequential, Pack = 1)]
internal struct ActorPlacement
{
    public const int Size = 68;

    public ushort              ModelId;
    public ActorPlacementFlags Flags;
    public byte                Reserved;
    public Matrix4x4           RenderMatrix;
}

// Bot: Reads placements as FFX's character pass (FUN_0082fe00) builds them: the matrix at +0x1D0 scaled
// by 1000, then x and y negated (FUN_0066d810). Drawn mirrors that pass's gate: enabled, +0x180 clear,
// +0x198 bit 5 clear, non-zero transparency, a graphic instance at +0x830.
internal static unsafe class ActorPlacementReader
{
    private const int RenderMatrixOffset    = 0x1D0;
    private const int HiddenOffset          = 0x180;
    private const int StateFlagsOffset      = 0x198;
    private const int GraphicInstanceOffset = 0x830;

    private const byte  StateSkipsRender = 0x20;
    private const float ModelScale       = 1000.0f;

    public static ActorPlacement Read(int slot)
    {
        byte*  actor = (byte*)ActorArray.Address(slot);
        Actor* typed = (Actor*)actor;

        bool enabled = ActorArray.IsEnabled(slot);
        bool drawn   = enabled
                    && actor[HiddenOffset] == 0
                    && (actor[StateFlagsOffset] & StateSkipsRender) == 0
                    && typed->chr_transparency_vec.current != 0.0f
                    && *(nint*)(actor + GraphicInstanceOffset) != 0;

        return new ActorPlacement
        {
            ModelId      = typed->chr_id,
            Flags        = (enabled ? ActorPlacementFlags.Enabled : 0) | (drawn ? ActorPlacementFlags.Drawn : 0),
            RenderMatrix = ReadRenderMatrix(actor),
        };
    }

    public static Matrix4x4 ReadRenderMatrix(byte* actor)
    {
        Matrix4x4 scaled = Matrix4x4.CreateScale(ModelScale) * *(Matrix4x4*)(actor + RenderMatrixOffset);
        Matrix4x4 negateXY = Matrix4x4.CreateScale(-1.0f, -1.0f, 1.0f);
        return scaled * negateXY;
    }
}
