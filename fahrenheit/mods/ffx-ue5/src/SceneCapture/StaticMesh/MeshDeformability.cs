using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: What a PMesh is capable of: Phyre has no static-mesh type, but a mesh with no skeleton matrices
// and no skinned segments has nothing to deform against.
internal readonly record struct MeshDeformation(
    uint SkeletonMatrices,
    uint SegmentCount,
    uint SkinnedSegments,
    uint ClothSegments)
{
    public bool CanDeform => SkeletonMatrices > 0 || SkinnedSegments > 0;
}

// Bot: Reads a PMesh's deformability off the asset itself, once, when the mesh is first seen.
internal sealed unsafe class MeshDeformability
{
    // Bot: PMesh field offsets, from Fahrenheit's petypes.g.cs.
    private const int SkeletonMatricesOffset = 0x08;
    private const int MeshSegmentsOffset     = 0x00;

    // Bot: PMeshSegmentBase field offsets.
    private const int SegmentSkinBonesOffset  = 0x08;
    private const int SegmentClothIndexOffset = 0x24;

    // Bot: "No cloth" convention is unconfirmed; 0 and -1 both count as none.
    private const int NoClothSentinelZero  = 0;
    private const int NoClothSentinelMinus = -1;

    private readonly PhyreLayout _layout;

    public MeshDeformability(PhyreLayout layout) => _layout = layout;

    public MeshDeformation Read(nint mesh)
    {
        if (!IsPlausible(mesh)) return default;

        uint skeletonMatrices = PhyreLayout.ArrayCount(mesh + SkeletonMatricesOffset);

        int segmentStride = _layout.MeshSegmentStride;
        if (segmentStride <= 0
            || !PhyreLayout.TryReadArray(mesh + MeshSegmentsOffset, out nint segments, out uint segmentCount))
        {
            return new MeshDeformation(skeletonMatrices, 0, 0, 0);
        }

        uint skinned = 0;
        uint cloth   = 0;

        for (uint s = 0; s < segmentCount; s++)
        {
            nint segment = segments + (nint)(s * (uint)segmentStride);

            if (PhyreLayout.ArrayCount(segment + SegmentSkinBonesOffset) > 0) skinned++;

            int clothIndex = *(int*)(segment + SegmentClothIndexOffset);
            if (clothIndex != NoClothSentinelZero && clothIndex != NoClothSentinelMinus) cloth++;
        }

        return new MeshDeformation(skeletonMatrices, segmentCount, skinned, cloth);
    }
}
