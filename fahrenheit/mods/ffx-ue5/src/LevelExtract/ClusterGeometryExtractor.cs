using System;
using System.Collections.Generic;
using System.Runtime.CompilerServices;
using System.Runtime.InteropServices;

using Windows.Win32.Foundation;
using Windows.Win32.Graphics.Direct3D11;

using Fahrenheit;

using static FfxUe5.NativePointer;

namespace FfxUe5;

// Bot: One segment's captured attributes, classified by buffer stride.
internal sealed class ExtractedSegment
{
    public required uint   MaterialIndex { get; init; }
    public required int    VertexCount   { get; init; }
    public required int    IndexCount    { get; init; }
    public required byte[] Positions     { get; init; }
    public required byte[] Indices       { get; init; }

    public byte[]? Normals { get; init; }
    public byte[]? Colours { get; init; }
    public byte[]? Uvs     { get; init; }
}

// Bot: One placed PMeshInstance: its name (reads back missing its first character) and its mesh's segments.
internal sealed class ExtractedObject
{
    public required string                 Name     { get; init; }
    public required List<ExtractedSegment> Segments { get; init; }
}

internal enum LevelExtractResult { Success, NotReady, NoData }

// Bot: Extracts a cluster's placed mesh geometry by capturing the raw bytes CreateBuffer receives
// while the cluster loads, correlated to PMesh segments by the address of each data block's
// m_buffers.m_u slot - Phyre passes that exact slot as CreateBuffer's out parameter.
internal sealed unsafe class ClusterGeometryExtractor
{
    // Bot: PMesh/segment/data block offsets, from fahrenheit-src petypes.g.cs.
    private const int MeshSegmentsOffset    = 0x00; // PMesh.m_meshSegments (PArray)
    private const int SegmentMaterialIndex  = 0x00; // PMeshSegmentBase.m_materialIndex
    private const int SegmentVertexData     = 0x28; // PMeshSegmentD3D11.m_vertexData (PArray)
    private const int SegmentIndexElemCount = 0x38; // m_indexData.m_elementCount
    private const int SegmentIndexBuffersMu = 0x48; // &m_indexData.m_buffers.m_u
    private const int BlockAttrStride       = 0x00; // PDataBlockBase.m_stride
    private const int BlockElemCount        = 0x04; // PDataBlockBase.m_elementCount
    private const int BlockBuffersMu        = 0x1C; // &m_buffers.m_u
    private const int InstanceMeshOffset    = 0x00; // PMeshInstance.m_mesh
    private const int InstanceNameOffset    = 0x2C; // PMeshInstance.m_name

    private const int PositionStride = 12;
    private const int NormalStride   = 12;
    private const int ColourStride   = 16;
    private const int UvStride       = 8;
    private const int IndexStride    = 2;

    private readonly FhLogger      _logger;
    private readonly PhyreLayout   _layout;
    private readonly ClusterLoader _loader;

    private readonly object _captureLock = new();
    private bool _captureArmed;
    private readonly List<(byte[] Data, nint OutSlot)> _captured = new();

    private ID3D11Device* _device;
    private bool _hookInstalled;

    public ClusterGeometryExtractor(FhLogger logger)
    {
        _logger = logger;
        _layout = new PhyreLayout(logger);
        _loader = new ClusterLoader(logger);
    }

    public void OnPlatformBound(FhModule owner, nint device)
    {
        _device = (ID3D11Device*)device;

        _hookInstalled = FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(_device).hook(owner, h_create_buffer);

        if (!_hookInstalled) _logger.Warning("[level-extract] CreateBuffer hook failed; extraction unavailable.");
    }

    public LevelExtractResult Extract(string clusterPath, out List<ExtractedObject> objects)
    {
        objects = new List<ExtractedObject>();

        if (_device == null || !_hookInstalled) return LevelExtractResult.NotReady;

        lock (_captureLock)
        {
            _captured.Clear();
            _captureArmed = true;
        }

        nint cluster = _loader.Load(clusterPath);

        Dictionary<nint, byte[]> bufferBySlot = new();
        lock (_captureLock)
        {
            _captureArmed = false;
            foreach ((byte[] data, nint slot) in _captured)
            {
                if (slot != 0) bufferBySlot[slot] = data;
            }
            _captured.Clear();
        }

        if (cluster == 0) return LevelExtractResult.NoData;

        try
        {
            IReadOnlyList<nint> members = FhApi.Clusters.objects_of(clusterPath);
            List<(nint Mesh, string Name)> instances = FindMeshInstances(members);

            Dictionary<nint, List<ExtractedSegment>> segmentsByMesh = new();
            foreach ((nint mesh, string name) in instances)
            {
                if (!segmentsByMesh.TryGetValue(mesh, out List<ExtractedSegment>? segments))
                {
                    segmentsByMesh[mesh] = segments = ExtractSegments(mesh, bufferBySlot);
                }

                if (segments.Count > 0)
                {
                    objects.Add(new ExtractedObject { Name = name, Segments = segments });
                }
            }

            return objects.Count > 0 ? LevelExtractResult.Success : LevelExtractResult.NoData;
        }
        finally
        {
            _loader.Release(cluster);
        }
    }

    // Bot: The cluster map registers both PMesh and PMeshInstance objects in one list. An instance is
    // any member whose +0x00 points at another member: a PMesh's own +0x00 is a PArray count word, so
    // it can never collide with a member pointer.
    private List<(nint Mesh, string Name)> FindMeshInstances(IReadOnlyList<nint> members)
    {
        HashSet<nint> memberSet = new(members);
        List<(nint Mesh, string Name)> instances = new();

        foreach (nint member in members)
        {
            if (!IsPlausible(member)) continue;

            nint mesh = *(nint*)(member + InstanceMeshOffset);
            if (!memberSet.Contains(mesh)) continue;

            instances.Add((mesh, ReadName(member)));
        }

        return instances;
    }

    private static string ReadName(nint instance)
    {
        nint buffer = *(nint*)(instance + InstanceNameOffset);
        return buffer == 0 ? string.Empty : Marshal.PtrToStringAnsi(buffer) ?? string.Empty;
    }

    private List<ExtractedSegment> ExtractSegments(nint mesh, Dictionary<nint, byte[]> bufferBySlot)
    {
        List<ExtractedSegment> result = new();

        int segmentStride = _layout.MeshSegmentStride;
        int blockStride   = _layout.DataBlockStride;
        if (segmentStride <= 0 || blockStride <= 0) return result;

        if (!PhyreLayout.TryReadArray(mesh + MeshSegmentsOffset, out nint segments, out uint segmentCount))
        {
            _logger.Warning($"[level-extract] mesh 0x{mesh:X8} has no readable segment array.");
            return result;
        }

        for (uint s = 0; s < segmentCount; s++)
        {
            nint segment = segments + (nint)(s * (uint)segmentStride);

            byte[]? positions = null, normals = null, colours = null, uvs = null;
            int vertexCount = 0;

            if (PhyreLayout.TryReadArray(segment + SegmentVertexData, out nint blocks, out uint blockCount))
            {
                for (uint b = 0; b < blockCount; b++)
                {
                    nint block = blocks + (nint)(b * (uint)blockStride);
                    if (!bufferBySlot.TryGetValue(block + BlockBuffersMu, out byte[]? data)) continue;

                    uint stride = *(uint*)(block + BlockAttrStride);
                    uint elems  = *(uint*)(block + BlockElemCount);

                    // Bot: Block 0 is the position stream; the remaining attributes classify by stride.
                    // Further stride-8 blocks (second UV sets) and skin streams are not carried.
                    if (b == 0 && stride == PositionStride) { positions = data; vertexCount = (int)elems; }
                    else if (stride == NormalStride && normals == null) normals = data;
                    else if (stride == ColourStride && colours == null) colours = data;
                    else if (stride == UvStride     && uvs     == null) uvs     = data;
                }
            }

            int indexCount = (int)*(uint*)(segment + SegmentIndexElemCount);
            bufferBySlot.TryGetValue(segment + SegmentIndexBuffersMu, out byte[]? indices);

            if (positions == null || indices == null || vertexCount <= 0 || indexCount <= 0)
            {
                _logger.Warning($"[level-extract] mesh 0x{mesh:X8} segment {s}: missing positions or indices; skipped.");
                continue;
            }

            if (positions.Length < vertexCount * PositionStride
             || indices.Length   < indexCount  * IndexStride
             || (normals != null && normals.Length < vertexCount * NormalStride)
             || (colours != null && colours.Length < vertexCount * ColourStride)
             || (uvs     != null && uvs.Length     < vertexCount * UvStride))
            {
                _logger.Warning(
                    $"[level-extract] mesh 0x{mesh:X8} segment {s}: captured buffers smaller than " +
                    $"declared counts (verts={vertexCount}, indices={indexCount}); skipped.");
                continue;
            }

            result.Add(new ExtractedSegment
            {
                MaterialIndex = *(uint*)(segment + SegmentMaterialIndex),
                VertexCount   = vertexCount,
                IndexCount    = indexCount,
                Positions     = positions,
                Indices       = indices,
                Normals       = normals,
                Colours       = colours,
                Uvs           = uvs,
            });
        }

        return result;
    }

    [UnmanagedCallConv(CallConvs = [ typeof(CallConvStdcall) ])]
    private HRESULT h_create_buffer(
        ID3D11Device*           device,
        D3D11_BUFFER_DESC*      desc,
        D3D11_SUBRESOURCE_DATA* initialData,
        ID3D11Buffer**          buffer)
    {
        HRESULT hr = FfxD3D11Calls.D3D11_ID3D11Device_CreateBuffer(device)
            .chain_from(h_create_buffer)
            .fnptr!(device, desc, initialData, buffer);

        if (hr == HRESULT.S_OK && desc != null && initialData != null && initialData->pSysMem != null)
        {
            lock (_captureLock)
            {
                if (_captureArmed)
                {
                    byte[] data = new ReadOnlySpan<byte>(initialData->pSysMem, (int)desc->ByteWidth).ToArray();
                    _captured.Add((data, (nint)buffer));
                }
            }
        }

        return hr;
    }
}
