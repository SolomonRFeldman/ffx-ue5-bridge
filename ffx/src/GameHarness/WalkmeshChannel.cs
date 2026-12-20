using System;

using Fahrenheit;
using Fahrenheit.FFX;

namespace FfxUe5;

// Bot: Publishes the room's walkmesh to ffx-game-harness, which plans walks over it: a new generation whenever FFX loads
// another one, or a script remaps a triangle group. Wire layout: WalkmeshLayout.
internal sealed unsafe class WalkmeshChannel
{
    // Bot: DAT_01301a84.. as FUN_0083d960 walks them: triangles (VpaTri, 16 bytes), their count, vertices
    // (VpaVertex, 8 bytes, field units times the scale), the scale, and the mesh header holding the vertex count.
    private const nint OffsetTriangles     = 0xF01A84;
    private const nint OffsetTriangleCount = 0xF01A88;
    private const nint OffsetVertices      = 0xF01A8C;
    private const nint OffsetScale         = 0xF01A90;
    private const nint OffsetNavMesh       = 0xF01A94;

    // Bot: DAT_013019d8[group] for the script-set groups FUN_0083e4e0 resolves through it.
    private const nint OffsetGroupRemap = 0xF019D8 + WalkmeshLayout.FirstRemappedGroup * 4;

    private readonly GenerationalSection _section = new(WalkmeshLayout.AnchorName, WalkmeshLayout.LayoutVersion);
    private readonly uint[]              _groupRemap = new uint[WalkmeshLayout.RemappedGroupCount];

    private (nint Triangles, int TriangleCount, nint Vertices) _shape;

    public void Open(FhLogger logger) => _section.Open(logger);

    public void Publish()
    {
        if (!_section.IsOpen) return;

        var shape = (Triangles: FhUtil.get_at<nint>(OffsetTriangles), TriangleCount: FhUtil.get_at<int>(OffsetTriangleCount), Vertices: FhUtil.get_at<nint>(OffsetVertices));
        bool remapped = ReadGroupRemap();
        if (shape == _shape && !remapped) return;

        _shape = shape;
        bool loaded = shape.Triangles != 0 && shape.TriangleCount > 0 && shape.Vertices != 0;
        int triangleCount = loaded ? shape.TriangleCount : 0;
        int vertexCount   = loaded ? ((VpaNavMesh*)FhUtil.get_at<nint>(OffsetNavMesh))->vertex_count : 0;

        int trianglesAt = WalkmeshLayout.OffTriangles;
        int verticesAt  = trianglesAt + triangleCount * WalkmeshLayout.TriangleSize;
        _section.Replace(verticesAt + vertexCount * WalkmeshLayout.VertexSize);

        _section.WriteUInt32(WalkmeshLayout.OffTriangleCount, (uint)triangleCount);
        _section.WriteUInt32(WalkmeshLayout.OffVertexCount, (uint)vertexCount);
        _section.WriteUInt32(WalkmeshLayout.OffScale, BitConverter.SingleToUInt32Bits(loaded ? FhUtil.get_at<float>(OffsetScale) : 0));
        for (int i = 0; i < _groupRemap.Length; i++)
            _section.WriteUInt32(WalkmeshLayout.OffGroupRemap + i * 4, _groupRemap[i]);

        if (loaded)
        {
            _section.WriteBytes(trianglesAt, Copy(shape.Triangles, triangleCount * WalkmeshLayout.TriangleSize), triangleCount * WalkmeshLayout.TriangleSize);
            _section.WriteBytes(verticesAt, Copy(shape.Vertices, vertexCount * WalkmeshLayout.VertexSize), vertexCount * WalkmeshLayout.VertexSize);
        }
        _section.Publish();
    }

    private bool ReadGroupRemap()
    {
        uint* live = FhUtil.ptr_at<uint>(OffsetGroupRemap);
        bool changed = false;
        for (int i = 0; i < _groupRemap.Length; i++)
        {
            if (_groupRemap[i] == live[i]) continue;
            _groupRemap[i] = live[i];
            changed = true;
        }
        return changed;
    }

    private static byte[] Copy(nint source, int length)
    {
        byte[] bytes = new byte[length];
        new ReadOnlySpan<byte>((void*)source, length).CopyTo(bytes);
        return bytes;
    }
}
