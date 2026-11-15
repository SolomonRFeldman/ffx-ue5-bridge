using System;
using System.Collections.Generic;
using System.Linq;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: A level's field effects: each fp entry's definition key and placement, and each definition's kind label.
// ModelsByEntry names the models the level's event scripts attach each entry to, empty for most.
internal sealed record LevelFieldEffects(string Level, ulong[] DefinitionByEntry, FpEntryPlacement[] PlacementByEntry,
                                         IReadOnlyDictionary<ulong, string> KindByDefinition)
{
    public string[][] ModelsByEntry { get; init; } = PlacementByEntry.Select(_ => Array.Empty<string>()).ToArray();
}

// Bot: Computes the field effect definition key of every fp entry in a level from FFX's own files: the level's map
// file (through sceOpen) and its HD fp textures (through the VBF). The key is the program's bytes with every
// room-local reference replaced by a digest of what it points to and authoring noise removed, so equal keys mean
// the same effect in any room.
internal sealed unsafe class FieldEffectKeyReader
{
    private const string CdRoot = "host0:/ffx/master/jppc/";
    private const string MapFile = "/bin/mapout.vpa";
    private const string HdRoot = "/FFX_Data/GameData/PS3Data/";
    private const string RoomTextures = "/fp/tex/";
    private const string ResidentTextures = HdRoot + "yonishi_data/dat_et/bat_eff/et_tex/tex/";

    private readonly FpBehaviourNames _behaviours = new();
    private readonly FpTextureDigests _digests = new();
    private FpTextureFolder? _resident;

    public int BehaviourCount => _behaviours.Count;

    // Bot: Null when the level has no map file. Game thread (CdFiles).
    public LevelFieldEffects? Read(string level)
    {
        byte* file = CdFiles.Read(CdRoot + level + MapFile, out int length);
        if (file == null) return null;

        FpSection? section;
        try
        {
            section = FpSection.FromMapFile(new ReadOnlySpan<byte>(file, length), _behaviours);
        }
        finally
        {
            NativeMemory.AlignedFree(file);
        }
        if (section == null) return new LevelFieldEffects(level, [], [], new Dictionary<ulong, string>());

        _resident ??= new FpTextureFolder(ResidentTextures);
        var textures = new FpTextureLookup(new FpTextureFolder(HdRoot + level + RoomTextures), _resident, _digests);
        var digester = new FpResourceDigester(section, textures);

        ulong[] keyByProgram = section.Programs.Select(program => KeyOf(program, digester)).ToArray();
        ulong[] definitionByEntry = section.EntryPrograms.Select(program => program < keyByProgram.Length
            ? keyByProgram[program]
            : throw new InvalidOperationException($"{level}: an fp entry runs program {program} of {keyByProgram.Length}")).ToArray();
        var kinds = new Dictionary<ulong, string>();
        foreach (uint program in section.EntryPrograms) kinds.TryAdd(keyByProgram[program], FieldEffectKindLabel.Of(section.Programs[program].BehaviourChain()));
        FpEntryPlacement[] placementByEntry = Enumerable.Range(0, section.EntryCount).Select(section.PlacementOf).ToArray();
        return new LevelFieldEffects(level, definitionByEntry, placementByEntry, kinds);
    }

    private static ulong KeyOf(FpProgram program, FpResourceDigester digester)
    {
        byte[] substituted = (byte[])program.Bytes.Clone();
        var descriptors = new List<byte[]>();
        foreach (FpSlot slot in program.Slots())
        {
            foreach (long keyframe in slot.KeyframeOffsets())
            {
                foreach (FpResourceField field in FpResourceFields.Of(slot.Behaviour))
                {
                    long position = keyframe + field.Offset;
                    if (position < 0 || position > substituted.Length - field.Size) continue;
                    long? index = field.Read(program.Bytes, position);
                    substituted.AsSpan((int)position, field.Size).Clear();
                    string resource = index is not long inRange ? "none"
                        : inRange < digester.CountOf(field.Kind) ? digester.DigestOf(field.Kind, inRange).Value
                        : "out-of-range";
                    descriptors.Add(FpBytes.Ascii($"{position:x}:{field.KindName}:{resource}"));
                }
            }
        }
        byte[] canonical = new FpProgramLayout(program).WithoutNoise(substituted);
        return Convert.ToUInt64(FpBytes.Digest(descriptors.Prepend(canonical)), 16);
    }
}

// Bot: A short label for what a program draws, from its behaviour chain.
internal static class FieldEffectKindLabel
{
    private static readonly (string Kind, Func<string, bool> Matches)[] Kinds =
    [
        ("lens flare", name => name.Contains("Lns")),
        ("rain", name => name == "pppDrawRain"),
        ("mesh", name => name.Contains("DrawMdl") || name.Contains("KeMdl")),
        ("sprite field", name => name == "pppDrawShapeField"),
        ("sprites", name => name.Contains("DrawShape") || name.Contains("KeShp") || name.StartsWith("pppShape")),
        ("light", name => name.Contains("PointLight")),
    ];

    public static string Of(IEnumerable<string> behaviourChain)
    {
        string[] chain = behaviourChain.ToArray();
        List<string> kinds = Kinds.Where(kind => chain.Any(kind.Matches)).Select(kind => kind.Kind).ToList();
        if (kinds.Contains("sprite field")) kinds.Remove("sprites");
        return kinds.Count == 0 ? "effect" : string.Join(" + ", kinds);
    }
}
