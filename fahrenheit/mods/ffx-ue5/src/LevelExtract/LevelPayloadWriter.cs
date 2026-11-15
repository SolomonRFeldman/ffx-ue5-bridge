using System.Collections.Generic;
using System.IO;
using System.Numerics;
using System.Text;

namespace FfxUe5;

// Bot: Flat little-endian binary payload ('FXLV' v2) consumed by the UE5 editor's transient level
// import. Strings are u16-length-prefixed UTF-8. Per object: instance name, segment count; per
// segment: material index, vertex/index counts, attribute flags (1 normals, 2 colours, 4 uvs), then
// positions f32x3, [normals f32x3], [colours f32x4], [uvs f32x2], indices u16. Then the room's field
// effect entries: count; per entry: entry index u16, definition u64, reach u16, script ID u16,
// position (field units), rotation (radians) and scale f32x3 each, kind label, u16 model count and the names of
// the models the room's event scripts attach the entry to.
internal static class LevelPayloadWriter
{
    private const uint Magic   = 0x564C5846; // 'FXLV'
    private const uint Version = 3;

    private const uint FlagNormals = 1;
    private const uint FlagColours = 2;
    private const uint FlagUvs     = 4;

    public static void Write(
        string outputPath, string clusterPath, List<ExtractedObject> objects, IReadOnlyList<ExtractedFieldEffect> fieldEffects)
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

        writer.Write(fieldEffects.Count);
        foreach (ExtractedFieldEffect effect in fieldEffects)
        {
            writer.Write((ushort)effect.Placement.Index);
            writer.Write(effect.Definition);
            writer.Write(effect.Reach);
            writer.Write(effect.Placement.ScriptId);
            WriteVector(writer, effect.Placement.Position);
            WriteVector(writer, effect.Placement.Rotation);
            WriteVector(writer, effect.Placement.Scale);
            WriteString(writer, effect.Kind);
            writer.Write((ushort)effect.Models.Length);
            foreach (string model in effect.Models) WriteString(writer, model);
        }
    }

    private static void WriteVector(BinaryWriter writer, Vector3 value)
    {
        writer.Write(value.X);
        writer.Write(value.Y);
        writer.Write(value.Z);
    }

    private static void WriteString(BinaryWriter writer, string value)
    {
        byte[] utf8 = Encoding.UTF8.GetBytes(value);
        writer.Write((ushort)utf8.Length);
        writer.Write(utf8);
    }
}
