using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: One joint of a mesh's matrix hierarchy, indexed by hierarchy matrix index.
internal sealed class ExtractedJoint
{
    public required string Name        { get; init; }
    public required int    ParentIndex { get; init; }
    public required byte[] DefaultPose { get; init; }
}

// Bot: One vertex data block exactly as Phyre declares it. The stream semantic is not carried in
// m_type, so every block is written out verbatim and identified from its contents downstream.
internal sealed class ExtractedVertexBlock
{
    public required uint   Stride       { get; init; }
    public required uint   ElementCount { get; init; }
    public required byte[] Data         { get; init; }

    public required (byte Type, int RenderType, uint Offset)[] Streams { get; init; }
}

// Bot: One segment's skin binding: which hierarchy joints its vertices are skinned to and the model part
// it belongs to (m_modeIndex), plus its indices and vertex blocks when the extraction read geometry.
internal sealed class ExtractedSkinBinding
{
    // Bot: The PMeshSegment, as FFX's draws of it name it while its cluster stays resident.
    public required nint Address       { get; init; }
    public required uint MaterialIndex { get; init; }
    public required int  MatrixIndex   { get; init; }
    public required int  ModeIndex     { get; init; }

    // Bot: The cloth patch FFX moves its painted vertices with, both 0xFFFF for none.
    public required ushort ClothPart { get; init; }
    public required ushort ClothCode { get; init; }

    public required (ushort Hierarchy, ushort Skeleton)[] SkinBones { get; init; }

    public int    VertexCount { get; set; }
    public int    IndexCount  { get; set; }
    public byte[] Indices     { get; set; } = Array.Empty<byte>();

    public List<ExtractedVertexBlock> Blocks { get; set; } = new();
}

// Bot: One PMesh: its joint hierarchy, its skeleton matrix palette, and its segments' bindings. A rigid
// mesh has no joints, no palette, and segments with no skin bones.
internal sealed class ExtractedMesh
{
    public required string                     Name                { get; init; }
    public required List<ExtractedJoint>       Joints              { get; init; }
    public required byte[]                     SkeletonMatrices    { get; init; }
    public required int                        SkeletonMatrixCount { get; init; }
    public required List<ExtractedSkinBinding> Segments            { get; init; }

    public bool IsSkinned => Joints.Count > 0;
}

// Bot: NotLoaded: loadPCluster returned nothing, which it does for a cluster FFX already holds and for a
// missing file.
internal enum CharacterExtractResult { Success, NotReady, NoData, NotLoaded }

// Bot: Reads a model cluster's meshes from the CPU-side PMesh structs. Geometry lives only in D3D11
// buffers, so readBuffer supplies it: captured at load, or read back from the GPU.
internal sealed unsafe class CharacterSkeletonExtractor
{
    // Bot: PMesh arrays, from fahrenheit-src petypes.g.cs.
    private const int MeshSegments         = 0x00; // PArray<PMeshSegment>
    private const int MeshSkeletonMatrices = 0x08; // PArray<PMatrix4>
    private const int MeshDefaultPose      = 0x18; // PArray<PMatrix4>
    private const int MeshMatrixNames      = 0x20; // PArray<PString>
    private const int MeshMatrixParents    = 0x28; // PArray<PInt32>

    // Bot: PMeshSegmentBase / PMeshSegmentD3D11.
    private const int SegmentMaterialIndex  = 0x00;
    private const int SegmentMatrixIndex    = 0x04;
    private const int SegmentSkinBones      = 0x08; // PArray<PSkinBoneRemap>
    private const int SegmentModeIndex      = 0x18;
    private const int SegmentClothPart      = 0x20;
    private const int SegmentClothCode      = 0x24;
    private const int SegmentVertexData     = 0x28; // PArray<PDataBlockD3D11>
    private const int SegmentIndexElemCount = 0x38; // m_indexData.m_elementCount
    private const int SegmentIndexBuffersMu = 0x48; // &m_indexData.m_buffers.m_u

    // Bot: PDataBlockBase and PVertexStream.
    private const int BlockStride       = 0x00;
    private const int BlockElementCount = 0x04;
    private const int BlockStreams      = 0x08; // PArray<PVertexStream>
    private const int BlockBuffersMu    = 0x1C; // &m_buffers.m_u
    private const int StreamOffset      = 0x00;
    private const int StreamRenderType  = 0x04;
    private const int StreamType        = 0x08;

    private const int MatrixBytes   = 0x40;
    private const int PointerBytes  = 4;
    private const int Int32Bytes    = 4;
    private const int SkinBoneBytes = 4;
    private const int StreamBytes   = 0xC;
    private const int IndexStride   = 2;

    private readonly FhLogger    _logger;
    private readonly PhyreLayout _layout;

    public CharacterSkeletonExtractor(FhLogger logger)
    {
        _logger = logger;
        _layout = new PhyreLayout(logger);
    }

    // Bot: From a cluster FFX already holds; nothing is loaded. Joints and skin bones only without
    // readBuffer. NotReady while no cluster of clusterPath is resident.
    public CharacterExtractResult ExtractResident(string clusterPath, Func<nint, byte[]?>? readBuffer,
                                                  out List<ExtractedMesh> meshes)
    {
        meshes = new List<ExtractedMesh>();

        if (_layout.MeshSegmentStride <= 0) return CharacterExtractResult.NotReady;

        IReadOnlyList<nint> members = ClusterSourceMap.Shared.ObjectsOf(clusterPath);
        if (members.Count == 0) return CharacterExtractResult.NotReady;

        ReadMeshes(members, readBuffer, meshes);
        return meshes.Count > 0 ? CharacterExtractResult.Success : CharacterExtractResult.NoData;
    }

    // Bot: Every slot holding an index or vertex buffer of a resident cluster's meshes, for a readback
    // to fill before ExtractResident reads the geometry. Empty while the cluster is not resident.
    public List<nint> ResidentBufferSlots(string clusterPath)
    {
        List<nint> slots = new();
        if (_layout.MeshSegmentStride <= 0 || _layout.DataBlockStride <= 0) return slots;

        HashSet<nint> seen = new();
        foreach ((nint mesh, string _) in ClusterMeshInstances.Find(ClusterSourceMap.Shared.ObjectsOf(clusterPath)))
        {
            if (!seen.Add(mesh) || !PhyreLayout.TryReadArray(mesh + MeshSegments, out nint segments, out uint segmentCount)) continue;

            for (uint s = 0; s < segmentCount; s++)
            {
                nint segment = segments + (nint)(s * (uint)_layout.MeshSegmentStride);
                slots.Add(segment + SegmentIndexBuffersMu);

                if (!PhyreLayout.TryReadArray(segment + SegmentVertexData, out nint blocks, out uint blockCount)) continue;
                for (uint b = 0; b < blockCount; b++) slots.Add(blocks + (nint)(b * (uint)_layout.DataBlockStride) + BlockBuffersMu);
            }
        }

        return slots;
    }

    // Bot: Joints plus geometry: loads the cluster with the capture armed, reads it, releases it.
    public CharacterExtractResult ExtractByLoading(string assetPath, ClusterLoader loader, VertexBufferCapture capture,
                                                   out List<ExtractedMesh> meshes)
    {
        meshes = new List<ExtractedMesh>();

        if (_layout.MeshSegmentStride <= 0) return CharacterExtractResult.NotReady;

        capture.Arm();
        nint cluster = loader.Load(assetPath);
        Dictionary<nint, byte[]> bufferBySlot = capture.Collect();

        if (cluster == 0) return CharacterExtractResult.NotLoaded;

        try
        {
            IReadOnlyList<nint> members = ClusterSourceMap.Shared.ObjectsOf(assetPath);
            int instances = ReadMeshes(members, slot => bufferBySlot.GetValueOrDefault(slot), meshes);
            if (meshes.Count > 0) return CharacterExtractResult.Success;

            _logger.Info($"[char-extract] {assetPath}: no mesh ({members.Count} cluster members, {instances} mesh instances, {bufferBySlot.Count} buffers captured)");
            return CharacterExtractResult.NoData;
        }
        finally
        {
            loader.Release(cluster);
        }
    }

    // Bot: Returns how many mesh instances the cluster held. Skinned meshes come first, in instance
    // order, so a model's first mesh is skinned whenever any is.
    private int ReadMeshes(IReadOnlyList<nint> members, Func<nint, byte[]?>? readBuffer, List<ExtractedMesh> meshes)
    {
        List<(nint Mesh, string Name)> instances = ClusterMeshInstances.Find(members);

        HashSet<nint> seen = new();
        List<ExtractedMesh> found = new();
        foreach ((nint mesh, string name) in instances)
        {
            if (!seen.Add(mesh)) continue;

            found.Add(ReadMesh(mesh, name, readBuffer));
        }

        meshes.AddRange(found.Where(mesh => mesh.IsSkinned));
        meshes.AddRange(found.Where(mesh => !mesh.IsSkinned));
        return instances.Count;
    }

    // Bot: A null readBuffer reads no geometry: segments then carry only their skin bones.
    private ExtractedMesh ReadMesh(nint mesh, string name, Func<nint, byte[]?>? readBuffer)
    {
        return new ExtractedMesh
        {
            Name                = name,
            Joints              = ReadJoints(mesh),
            SkeletonMatrices    = ReadMatrices(mesh + MeshSkeletonMatrices, out int paletteCount),
            SkeletonMatrixCount = paletteCount,
            Segments            = ReadSegments(mesh, name, readBuffer),
        };
    }

    // Bot: Names, parents and default pose are parallel arrays, all empty for a rigid mesh.
    private static List<ExtractedJoint> ReadJoints(nint mesh)
    {
        PhyreLayout.TryReadArray(mesh + MeshMatrixNames,   out nint names,   out uint nameCount);
        PhyreLayout.TryReadArray(mesh + MeshMatrixParents, out nint parents, out _);
        PhyreLayout.TryReadArray(mesh + MeshDefaultPose,   out nint poses,   out _);

        List<ExtractedJoint> joints = new((int)nameCount);
        for (uint i = 0; i < nameCount; i++)
        {
            // Bot: Phyre tags bit 0 of a serialized PString pointer; reading it raw starts one byte
            // into the text.
            nint namePtr = *(nint*)(names + (nint)(i * PointerBytes)) & ~1;

            joints.Add(new ExtractedJoint
            {
                Name        = namePtr == 0 ? string.Empty : Marshal.PtrToStringAnsi(namePtr) ?? string.Empty,
                ParentIndex = *(int*)(parents + (nint)(i * Int32Bytes)),
                DefaultPose = new ReadOnlySpan<byte>((void*)(poses + (nint)(i * MatrixBytes)), MatrixBytes).ToArray(),
            });
        }

        return joints;
    }

    private static byte[] ReadMatrices(nint array, out int count)
    {
        count = 0;
        if (!PhyreLayout.TryReadArray(array, out nint elements, out uint matrixCount)) return Array.Empty<byte>();

        count = (int)matrixCount;
        return new ReadOnlySpan<byte>((void*)elements, count * MatrixBytes).ToArray();
    }

    private List<ExtractedSkinBinding> ReadSegments(nint mesh, string name, Func<nint, byte[]?>? readBuffer)
    {
        List<ExtractedSkinBinding> result = new();

        if (!PhyreLayout.TryReadArray(mesh + MeshSegments, out nint segments, out uint segmentCount)) return result;

        int stride = _layout.MeshSegmentStride;
        for (uint s = 0; s < segmentCount; s++)
        {
            nint segment = segments + (nint)(s * (uint)stride);

            (ushort, ushort)[] skinBones = Array.Empty<(ushort, ushort)>();
            if (PhyreLayout.TryReadArray(segment + SegmentSkinBones, out nint bones, out uint boneCount))
            {
                skinBones = new (ushort, ushort)[boneCount];
                for (uint b = 0; b < boneCount; b++)
                {
                    nint entry = bones + (nint)(b * SkinBoneBytes);
                    skinBones[b] = (*(ushort*)entry, *(ushort*)(entry + 2));
                }
            }

            ExtractedSkinBinding binding = new()
            {
                Address       = segment,
                MaterialIndex = *(uint*)(segment + SegmentMaterialIndex),
                MatrixIndex   = *(int*)(segment + SegmentMatrixIndex),
                ModeIndex     = *(int*)(segment + SegmentModeIndex),
                ClothPart     = *(ushort*)(segment + SegmentClothPart),
                ClothCode     = *(ushort*)(segment + SegmentClothCode),
                SkinBones     = skinBones,
            };
            if (readBuffer != null) ReadGeometry(segment, name, s, readBuffer, binding);

            result.Add(binding);
        }

        return result;
    }

    private void ReadGeometry(nint segment, string name, uint index, Func<nint, byte[]?> readBuffer, ExtractedSkinBinding binding)
    {
        binding.Blocks  = ReadBlocks(segment, readBuffer);
        binding.Indices = readBuffer(segment + SegmentIndexBuffersMu) ?? Array.Empty<byte>();

        int indexCount = (int)*(uint*)(segment + SegmentIndexElemCount);
        if (binding.Indices.Length < indexCount * IndexStride)
        {
            _logger.Warning($"[char-extract] '{name}' seg{index}: index buffer missing or short " +
                            $"({binding.Indices.Length} bytes for {indexCount} indices).");
            indexCount = 0;
        }

        binding.IndexCount  = indexCount;
        binding.VertexCount = binding.Blocks.Count > 0 ? (int)binding.Blocks[0].ElementCount : 0;
    }

    private List<ExtractedVertexBlock> ReadBlocks(nint segment, Func<nint, byte[]?> readBuffer)
    {
        List<ExtractedVertexBlock> result = new();

        int blockStride = _layout.DataBlockStride;
        if (blockStride <= 0) return result;
        if (!PhyreLayout.TryReadArray(segment + SegmentVertexData, out nint blocks, out uint blockCount)) return result;

        for (uint b = 0; b < blockCount; b++)
        {
            nint block = blocks + (nint)(b * (uint)blockStride);
            byte[]? data = readBuffer(block + BlockBuffersMu);
            if (data == null) continue;

            (byte, int, uint)[] streams = Array.Empty<(byte, int, uint)>();
            if (PhyreLayout.TryReadArray(block + BlockStreams, out nint declared, out uint streamCount))
            {
                streams = new (byte, int, uint)[streamCount];
                for (uint t = 0; t < streamCount; t++)
                {
                    nint stream = declared + (nint)(t * StreamBytes);
                    streams[t] = (*(byte*)(stream + StreamType), *(int*)(stream + StreamRenderType), *(uint*)(stream + StreamOffset));
                }
            }

            result.Add(new ExtractedVertexBlock
            {
                Stride       = *(uint*)(block + BlockStride),
                ElementCount = *(uint*)(block + BlockElementCount),
                Data         = data,
                Streams      = streams,
            });
        }

        return result;
    }
}
