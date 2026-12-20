using System.Collections.Generic;
using System.IO;
using System.Text;

namespace FfxUe5;

// Bot: The 'FXSK' v5 payload read by the plugin's FFFXSkeletonFile, little-endian in Write's order.
// Strings are u16-length-prefixed UTF-8; a joints-only payload has no vertex blocks or indices.
internal static class CharacterSkeletonWriter
{
    private const uint Magic   = 0x4B535846; // 'FXSK'
    private const uint Version = 5;

    private const int IndexStride = 2;
    private const int MatrixBytes = 0x40;

    public static void Write(string outputPath, string clusterPath, ushort modelId, ChrData chr, List<ExtractedMesh> meshes)
    {
        string? directory = Path.GetDirectoryName(outputPath);
        if (!string.IsNullOrEmpty(directory)) Directory.CreateDirectory(directory);

        using FileStream stream = File.Create(outputPath);
        Write(stream, clusterPath, modelId, chr, meshes);
    }

    public static byte[] ToBytes(string clusterPath, ushort modelId, ChrData chr, List<ExtractedMesh> meshes)
    {
        using MemoryStream stream = new();
        Write(stream, clusterPath, modelId, chr, meshes);
        return stream.ToArray();
    }

    private static void Write(Stream stream, string clusterPath, ushort modelId, ChrData chr, List<ExtractedMesh> meshes)
    {
        using BinaryWriter writer = new(stream, Encoding.UTF8, leaveOpen: true);

        writer.Write(Magic);
        writer.Write(Version);
        WriteString(writer, clusterPath);
        writer.Write(modelId);
        WriteChrData(writer, chr);
        writer.Write(meshes.Count);

        foreach (ExtractedMesh mesh in meshes)
        {
            WriteString(writer, mesh.Name);

            writer.Write(mesh.Joints.Count);
            foreach (ExtractedJoint joint in mesh.Joints)
            {
                WriteString(writer, joint.Name);
                writer.Write(joint.ParentIndex);
                writer.Write(joint.DefaultPose, 0, MatrixBytes);
            }

            writer.Write(mesh.SkeletonMatrixCount);
            writer.Write(mesh.SkeletonMatrices, 0, mesh.SkeletonMatrixCount * MatrixBytes);

            writer.Write(mesh.Segments.Count);
            foreach (ExtractedSkinBinding segment in mesh.Segments)
            {
                writer.Write(segment.MaterialIndex);
                writer.Write(segment.MatrixIndex);
                writer.Write(segment.ModeIndex);
                writer.Write(segment.SkinBones.Length);

                foreach ((ushort hierarchy, ushort skeletonIndex) in segment.SkinBones)
                {
                    writer.Write(hierarchy);
                    writer.Write(skeletonIndex);
                }

                writer.Write(segment.VertexCount);
                writer.Write(segment.IndexCount);
                writer.Write(segment.Indices, 0, segment.IndexCount * IndexStride);

                writer.Write(segment.Blocks.Count);
                foreach (ExtractedVertexBlock block in segment.Blocks)
                {
                    writer.Write(block.Stride);
                    writer.Write(block.ElementCount);

                    writer.Write(block.Streams.Length);
                    foreach ((byte type, int renderType, uint offset) in block.Streams)
                    {
                        writer.Write(type);
                        writer.Write(renderType);
                        writer.Write(offset);
                    }

                    int length = (int)(block.Stride * block.ElementCount);
                    writer.Write(length);
                    writer.Write(block.Data, 0, length);
                }
            }
        }
    }

    private static void WriteChrData(BinaryWriter writer, ChrData chr)
    {
        writer.Write(chr.Bones.Count);
        foreach (ChrBone bone in chr.Bones)
        {
            writer.Write(bone.Parent);
            foreach (short field in bone.Rest) writer.Write(field);
        }

        writer.Write(chr.Parts.Count);
        foreach (ChrPart part in chr.Parts)
        {
            writer.Write(part.Bone);
            writer.Write(part.Skinned);
        }

        writer.Write(chr.Relations.Count);
        foreach (ChrRelation relation in chr.Relations)
        {
            writer.Write(relation.SourceModel);
            writer.Write((ushort)relation.BoneByChannel.Length);
            foreach (ushort bone in relation.BoneByChannel) writer.Write(bone);
        }

        writer.Write(chr.TranslationFactor);

        writer.Write(chr.Points.Count);
        foreach (ChrPoint point in chr.Points)
        {
            writer.Write(point.Point);
            writer.Write(point.Bone);
            writer.Write(point.Offset.X);
            writer.Write(point.Offset.Y);
            writer.Write(point.Offset.Z);
        }
    }

    private static void WriteString(BinaryWriter writer, string value)
    {
        byte[] utf8 = Encoding.UTF8.GetBytes(value);
        writer.Write((ushort)utf8.Length);
        writer.Write(utf8);
    }
}
