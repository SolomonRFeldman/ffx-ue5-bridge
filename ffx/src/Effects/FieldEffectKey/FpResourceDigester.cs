using System;
using System.Collections.Generic;
using System.Linq;

namespace FfxUe5;

// Bot: A resource's content digest and the labelled canonical parts it hashes.
internal sealed class FpResourceDigest
{
    public FpResourceDigest(List<(string Label, byte[] Content)> parts)
    {
        Parts = parts;
        Value = FpBytes.Digest(parts.Select(part => FpBytes.Concat(FpBytes.Ascii(part.Label + "="), part.Content)));
    }

    public List<(string Label, byte[] Content)> Parts { get; }
    public string Value { get; }
}

// Bot: Content digests of a room's shapes, models and vertex sets with their room-local addresses removed.
internal sealed class FpResourceDigester
{
    // Bot: A vertex set's model index when it has no model (FUN_00769230).
    private const short VertexSetWithoutModel = -0x6FE8;

    private readonly FpSection _section;
    private readonly FpTextureLookup _textures;
    private readonly Dictionary<(FpResourceKind, long), FpResourceDigest> _cache = new();

    public FpResourceDigester(FpSection section, FpTextureLookup textures)
    {
        _section = section;
        _textures = textures;
    }

    public long CountOf(FpResourceKind kind) => kind switch
    {
        FpResourceKind.Shape => _section.ShapeCount,
        FpResourceKind.Model => _section.ModelCount,
        _ => _section.VertexSetCount,
    };

    public FpResourceDigest DigestOf(FpResourceKind kind, long index)
    {
        if (_cache.TryGetValue((kind, index), out FpResourceDigest? digest)) return digest;
        digest = kind switch
        {
            FpResourceKind.Shape => Shape(index),
            FpResourceKind.Model => Model(index),
            _ => VertexSet(index),
        };
        return _cache[(kind, index)] = digest;
    }

    private byte[] CanonicalTexture(FpTex0 tex0)
    {
        FpTextureResolution resolution = _textures.Resolve(tex0);
        string identity = resolution.ContentDigest ?? $"unresolved:{resolution.Outcome}";
        return FpBytes.Concat(tex0.RoomIndependentBytes(), FpBytes.Ascii(identity));
    }

    // Bot: Shape +6 s16 frame count, +0xE u16 byte size; frames from +0x10, 8 each, s16 sub-shape offset; TEX0 at
    // sub-shape +0x10 (FUN_00715170).
    private FpResourceDigest Shape(long index)
    {
        long start = _section.ShapeOffsets[index];
        int size = FpBytes.U16(_section.Data, start + 0xE);
        byte[] blob = FpBytes.Slice(_section.Data, start, start + size);
        int frameCount = FpBytes.I16(blob, 6);

        var subShapes = new SortedSet<int>();
        for (int frame = 0; frame < frameCount; frame++) subShapes.Add(FpBytes.I16(blob, 0x10 + 8 * frame));

        var textures = new List<(string, byte[])>();
        foreach (int subShape in subShapes)
        {
            int tex0Position = subShape + 0x10;
            if (tex0Position < 0 || tex0Position > blob.Length - 8) continue;
            byte[] identity = CanonicalTexture(new FpTex0(FpBytes.U64(blob, tex0Position)));
            identity.AsSpan(0, 8).CopyTo(blob.AsSpan(tex0Position));
            textures.Add(($"texture@{FpBytes.PythonHex(subShape)}", identity));
        }
        return new FpResourceDigest([("shape bytes", blob), .. textures]);
    }

    // Bot: Model record 0x20: s32 vertex count +0, normal count +4, TEX0 +0xC; section offsets of vertices (6 bytes
    // each) +0x14, normals (6 each) +0x18 and the packet header +0x1C (relocated by FUN_00711fa0). The packet header
    // runs up to the vertices; its +0x18 holds the model's own table index in some rooms, and it ends with a 0xFFFF
    // terminator followed by uninitialised alignment bytes.
    private FpResourceDigest Model(long index)
    {
        byte[] record = _section.ModelRecord(index);
        int vertexCount = FpBytes.I32(record, 0), normalCount = FpBytes.I32(record, 4);
        long vertices = FpBytes.U32(record, 0x14), normals = FpBytes.U32(record, 0x18), header = FpBytes.U32(record, 0x1C);
        byte[] rawTex0 = FpBytes.Slice(record, 0xC, 0x14);
        byte[] identity = CanonicalTexture(new FpTex0(FpBytes.U64(record, 0xC)));
        byte[] tex0Replacement = identity[..8];
        record = FpBytes.Assign(record, 0xC, 0x14, tex0Replacement);
        record = FpBytes.Assign(record, 0x14, 0x20, new byte[12]);

        byte[] data = _section.Data;
        var blocks = new List<(string, byte[])>();
        if (header != 0 && vertices > header)
        {
            byte[] packetHeader = FpBytes.Slice(data, header, vertices);
            packetHeader = FpBytes.Assign(packetHeader, 0x18, 0x1C, new byte[4]);
            packetHeader = WithoutAlignmentTail(packetHeader);
            blocks.Add(("packet header", WithoutTex0(packetHeader, rawTex0, tex0Replacement)));
        }
        else if (header != 0)
        {
            blocks.Add(("packet header", FpBytes.Slice(data, header, _section.Layout.EndOf(header))));
        }

        if (vertices != 0 && normals != 0)
        {
            blocks.Add(("vertices", FpBytes.Slice(data, vertices, vertices + 6L * vertexCount)));
            blocks.Add(("normals", FpBytes.Slice(data, normals, normals + 6L * normalCount)));
        }
        else if (vertices != 0)
        {
            byte[] block = FpBytes.Slice(data, vertices, _section.Layout.EndOf(vertices));
            int end = block.Length;
            while (end > 0 && block[end - 1] == 0) end--;
            blocks.Add(("vertex-only block", block[..end]));
        }
        return new FpResourceDigest([("model record", record), ("texture", identity), .. blocks]);
    }

    private static byte[] WithoutAlignmentTail(byte[] packetHeader)
    {
        int tailStart = Math.Max(0, packetHeader.Length - 16) & ~1;
        int terminator = packetHeader.AsSpan(tailStart).LastIndexOf([(byte)0xFF, (byte)0xFF]);
        if (terminator < 0) return packetHeader;
        terminator += tailStart;
        return terminator % 2 == 0 ? packetHeader[..(terminator + 2)] : packetHeader;
    }

    private static byte[] WithoutTex0(byte[] block, byte[] rawTex0, byte[] replacement)
    {
        if (rawTex0.AsSpan().SequenceEqual(new byte[8])) return block;
        byte[] canonical = (byte[])block.Clone();
        for (int position = 0; position < canonical.Length - 7; position += 4)
        {
            if (canonical.AsSpan(position, 8).SequenceEqual(rawTex0)) replacement.CopyTo(canonical, position);
        }
        return canonical;
    }

    // Bot: Vertex set 8 bytes: s16 model index, s16 vertex count, offset of the u16 vertex indices (FUN_00769230).
    private FpResourceDigest VertexSet(long index)
    {
        byte[] record = _section.VertexSetRecord(index);
        short modelIndex = FpBytes.I16(record, 0), count = FpBytes.I16(record, 2);
        long pointer = FpBytes.U32(record, 4);
        byte[] vertexIndices = FpBytes.Slice(_section.Data, pointer, pointer + 2L * Math.Max((int)count, 0));
        var parts = new List<(string, byte[])> { ("vertex count", BitConverter.GetBytes(count)), ("vertex indices", vertexIndices) };
        if (modelIndex == VertexSetWithoutModel || modelIndex < 0 || modelIndex >= _section.ModelCount) return new FpResourceDigest(parts);

        FpResourceDigest model = DigestOf(FpResourceKind.Model, modelIndex);
        parts.AddRange(model.Parts.Select(part => ("model " + part.Label, part.Content)));
        return new FpResourceDigest(parts);
    }
}
