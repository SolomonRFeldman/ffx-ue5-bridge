using System;
using System.IO.MemoryMappedFiles;
using System.Numerics;

using FfxUe5;

using static FfxUe5.WalkmeshLayout;

namespace FfxGameHarness;

// Bot: Reads FFX_UE5_GameHarnessWalkmesh, a generational section the mod replaces whenever FFX loads another walkmesh.
internal sealed class WalkmeshReader : IDisposable
{
    private readonly GenerationalSectionReader<Walkmesh> _section = new(AnchorName, [LayoutVersion], "walkmesh", (view, _) => Load(view));

    public Walkmesh Current() => _section.Current();

    public (string Key, Walkmesh Section) CurrentKeyed() => _section.CurrentKeyed();

    private static Walkmesh Load(MemoryMappedViewAccessor view)
    {
        int   triangleCount = (int)view.ReadUInt32(OffTriangleCount);
        int   vertexCount   = (int)view.ReadUInt32(OffVertexCount);
        float scale         = view.ReadSingle(OffScale);
        if (triangleCount == 0) throw new HarnessException("FFX has no walkmesh loaded here (title screen, battle, or a room without one)");

        var groupRemap = new uint[RemappedGroupCount];
        for (int i = 0; i < groupRemap.Length; i++) groupRemap[i] = view.ReadUInt32(OffGroupRemap + i * 4);

        var triangles = new WalkTriangle[triangleCount];
        for (int i = 0; i < triangleCount; i++)
        {
            int  at    = OffTriangles + i * TriangleSize;
            uint flags = view.ReadUInt32(at + 12);
            triangles[i] = new WalkTriangle(
                view.ReadInt16(at), view.ReadInt16(at + 2), view.ReadInt16(at + 4),
                view.ReadInt16(at + 6), view.ReadInt16(at + 8), view.ReadInt16(at + 10),
                (int)(flags & 0x7F), (int)(flags >> 7 & 0x3));
        }

        int verticesAt = OffTriangles + triangleCount * TriangleSize;
        var vertices = new Vector3[vertexCount];
        for (int i = 0; i < vertexCount; i++)
        {
            int at = verticesAt + i * VertexSize;
            vertices[i] = new Vector3(view.ReadInt16(at), view.ReadInt16(at + 2), view.ReadInt16(at + 4)) / scale;
        }

        return new Walkmesh(vertices, triangles, groupRemap);
    }

    public void Dispose() => _section.Dispose();
}
