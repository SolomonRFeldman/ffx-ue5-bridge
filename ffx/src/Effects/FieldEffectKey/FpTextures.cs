using System;
using System.Buffers.Binary;
using System.Collections.Generic;
using System.Text;
using System.Text.RegularExpressions;

using Fahrenheit;

namespace FfxUe5;

// Bot: A GS TEX0 register; TBP0, CBP and CSA are VRAM addresses and so room-local.
internal readonly record struct FpTex0(ulong Value)
{
    private const ulong RoomLocalMask = 0x3FFFUL | (0x3FFFUL << 37) | (0x1FUL << 56);

    public int BasePointer => (int)(Value & 0x3FFF);
    public int PixelFormat => (int)((Value >> 20) & 0x3F);
    public int Width => 1 << (int)((Value >> 26) & 0xF);
    public int Height => 1 << (int)((Value >> 30) & 0xF);

    public byte[] RoomIndependentBytes()
    {
        var bytes = new byte[8];
        BinaryPrimitives.WriteUInt64LittleEndian(bytes, Value & ~RoomLocalMask);
        return bytes;
    }
}

// Bot: What a TEX0 resolves to: the HD texture's content digest, or why there is none (the outcome text is part
// of the key).
internal readonly record struct FpTextureResolution(string? ContentDigest, string Outcome);

// Bot: The HD textures a folder's TexList.txt names, <TBP>_<PSM>_<X>_<Y>_<W>_<H>.dds.phyre, indexed by (TBP, PSM)
// as FUN_006604d0 matches them. FFX reads the list (FUN_00670fe0 -> FUN_00671300) and opens each name in the
// folder's D3D11/; a folder with no list has no textures to FFX either.
internal sealed partial class FpTextureFolder
{
    private const string ListFile = "TexList.txt";
    private const string TextureFolder = "D3D11/";

    private readonly Dictionary<(int Tbp, int Psm), List<(int Width, int Height, string Path)>> _byAddress = new();
    private readonly HashSet<int> _basePointers = new();

    [GeneratedRegex(@"^(\d+)_(\d+)_\d+_\d+_(\d+)_(\d+)\.dds\.phyre$", RegexOptions.IgnoreCase)]
    private static partial Regex TextureName();

    // Bot: folder is a VBF path ending in '/', e.g. "/FFX_Data/GameData/PS3Data/map/bsil/bsil05/fp/tex/".
    public FpTextureFolder(string folder)
    {
        if (!VbfFiles.TryRead(folder + ListFile, out byte[] list)) return;
        foreach (string line in Encoding.Latin1.GetString(list).Split('\n'))
        {
            string name = line.Trim();
            Match match = TextureName().Match(name);
            if (!match.Success) continue;
            int tbp = int.Parse(match.Groups[1].Value), psm = int.Parse(match.Groups[2].Value);
            int width = int.Parse(match.Groups[3].Value), height = int.Parse(match.Groups[4].Value);
            if (!_byAddress.TryGetValue((tbp, psm), out var candidates)) _byAddress[(tbp, psm)] = candidates = new();
            candidates.Add((width, height, folder + TextureFolder + name));
            _basePointers.Add(tbp);
        }
    }

    public string? Find(FpTex0 tex0)
    {
        if (!_byAddress.TryGetValue((tex0.BasePointer, tex0.PixelFormat), out var candidates)) return null;
        foreach ((int width, int height, string path) in candidates)
            if (width == tex0.Width && height == tex0.Height) return path;
        return candidates[0].Path;
    }

    public bool HasBasePointer(int basePointer) => _basePointers.Contains(basePointer);
}

// Bot: Content digests of HD textures, by VBF path. Identical artwork differs only in the source path a .dds.phyre
// embeds after "PS3Data/", so that is zeroed first.
internal sealed class FpTextureDigests
{
    private static readonly byte[] SourcePathMarker = "PS3Data/"u8.ToArray();

    private readonly Dictionary<string, string> _byPath = new(StringComparer.OrdinalIgnoreCase);

    public string Of(string path)
    {
        if (_byPath.TryGetValue(path, out string? digest)) return digest;
        if (!VbfFiles.TryRead(path, out byte[] data)) throw new InvalidOperationException($"{path} is in its TexList.txt but could not be read");

        int start = data.AsSpan().IndexOf(SourcePathMarker);
        if (start >= 0)
        {
            int length = data.AsSpan(start).IndexOf((byte)0);
            if (length < 0) throw new InvalidOperationException($"{path}: its source path has no terminator");
            data.AsSpan(start, length).Clear();
        }
        return _byPath[path] = FpBytes.Digest([data]);
    }
}

// Bot: Resolves a TEX0 against the room's fp textures, then the resident field effect set (et_tex).
internal sealed class FpTextureLookup
{
    private readonly FpTextureFolder _room;
    private readonly FpTextureFolder _resident;
    private readonly FpTextureDigests _digests;

    public FpTextureLookup(FpTextureFolder room, FpTextureFolder resident, FpTextureDigests digests)
    {
        _room = room;
        _resident = resident;
        _digests = digests;
    }

    public FpTextureResolution Resolve(FpTex0 tex0)
    {
        if (tex0.BasePointer == 0) return new(null, "no texture");
        if (_room.Find(tex0) is string roomPath) return new(_digests.Of(roomPath), "resolved in room fp folder");
        if (_resident.Find(tex0) is string residentPath) return new(_digests.Of(residentPath), "resolved in resident et_tex");
        return _room.HasBasePointer(tex0.BasePointer)
            ? new(null, "unresolved: TBP present with another PSM")
            : new(null, $"unresolved: no file at TBP {tex0.BasePointer}");
    }
}

// Bot: Reads files out of FFX's VBF archive by path, as Phyre's PStreamFile opens them (Fahrenheit's file loader
// applies mods' replacements).
internal static class VbfFiles
{
    public static bool TryRead(string path, out byte[] data)
    {
        using var file = new FhVbfFileScope(path);
        uint size = file.get_file_size();
        data = size == 0 ? [] : new byte[size];
        return size != 0 && file.read(data) == size;
    }
}
