using System.Collections.Generic;
using System.IO;
using System.Text;

namespace FfxUe5;

// Bot: Flat little-endian binary payload ('FXLV' v1) consumed by the UE5 editor's transient level
// import. Strings are u16-length-prefixed UTF-8. Per object: instance name, segment count; per
// segment: material index, vertex/index counts, attribute flags (1 normals, 2 colours, 4 uvs), then
// positions f32x3, [normals f32x3], [colours f32x4], [uvs f32x2], indices u16.
internal static class LevelPayloadWriter
{
    private const uint Magic   = 0x564C5846; // 'FXLV'
    private const uint Version = 1;

    private const uint FlagNormals = 1;
    private const uint FlagColours = 2;
    private const uint FlagUvs     = 4;

    public static void Write(string outputPath, string clusterPath, List<ExtractedObject> objects)
    {
        string? directory = Path.GetDirectoryName(outputPath);
        if (!string.IsNullOrEmpty(directory)) Directory.CreateDirectory(directory);

        using FileStream   stream = File.Create(outputPath);
        using BinaryWriter writer = new(stream);

        writer.Write(Magic);
        writer.Write(Version);
        WriteString(writer, clusterPath);
        writer.Write(objects.Count);

        foreach (ExtractedObject obj in objects)
        {
            WriteString(writer, obj.Name);
            writer.Write(obj.Segments.Count);

            foreach (ExtractedSegment segment in obj.Segments)
            {
                uint flags = (segment.Normals != null ? FlagNormals : 0)
                           | (segment.Colours != null ? FlagColours : 0)
                           | (segment.Uvs     != null ? FlagUvs     : 0);

                writer.Write(segment.MaterialIndex);
                writer.Write(segment.VertexCount);
                writer.Write(segment.IndexCount);
                writer.Write(flags);

                writer.Write(segment.Positions, 0, segment.VertexCount * 12);
                if (segment.Normals != null) writer.Write(segment.Normals, 0, segment.VertexCount * 12);
                if (segment.Colours != null) writer.Write(segment.Colours, 0, segment.VertexCount * 16);
                if (segment.Uvs     != null) writer.Write(segment.Uvs,     0, segment.VertexCount * 8);
                writer.Write(segment.Indices, 0, segment.IndexCount * 2);
            }
        }
    }

    private static void WriteString(BinaryWriter writer, string value)
    {
        byte[] utf8 = Encoding.UTF8.GetBytes(value);
        writer.Write((ushort)utf8.Length);
        writer.Write(utf8);
    }
}
