using System;
using System.Collections.Generic;
using System.Numerics;
using System.Runtime.InteropServices;

namespace FfxUe5;

// Bot: One bone of a model's CHRDATA skeleton: its parent (-1 for the root) and its rest pose as FFX
// stores it: rotation xyz in centidegrees, translation xyz in thousandths, scale xyz in 4096ths.
internal sealed record ChrBone(short Parent, short[] Rest);

// Bot: One part of a model, matched to a mesh by its segments' m_modeIndex: placed on Bone, unless a
// skin record marks it skinned.
internal sealed record ChrPart(ushort Bone, bool Skinned);

// Bot: How the model plays SourceModel's clips: channel bone c drives BoneByChannel[c], 0xFFFF none.
internal sealed record ChrRelation(ushort SourceModel, ushort[] BoneByChannel);

// Bot: Where FFX puts one of the model's points (FUN_008350f0): Offset, in model units, in Bone's frame.
internal sealed record ChrPoint(byte Point, ushort Bone, Vector3 Offset);

// Bot: What FFX reads from a model's CHRDATA to animate it: skeleton and parts, its relations to other
// models' clips, the factor that takes clip translation channels to model units, and its points.
internal sealed record ChrData(List<ChrBone> Bones, List<ChrPart> Parts, List<ChrRelation> Relations, float TranslationFactor, List<ChrPoint> Points);

// Bot: Reads a model's CHRDATA, FFX's file +0 (FUN_00825760 / FUN_00825ee0), from disk or a live actor.
// Its pointers are relative to the address at +0x00 (FUN_008256f0), so one reader serves both. Sections:
// 0 skeleton (FUN_008277f0), 2 points (FUN_008350f0), 4 relation tables (FUN_00838f70), 9 model parameters.
internal static unsafe class ChrDataReader
{
    private const int ContainerBase         = 0x00;
    private const int ContainerSectionCount = 0x04;
    private const int ContainerSections     = 0x10;
    private const int SectionStride         = 0x08;
    private const int SectionCountField     = 0x04;

    private const int SkeletonSection  = 0;
    private const int PointSection     = 2;
    private const int RelationSection  = 4;
    private const int ParameterSection = 9;

    private const int HeaderBase      = 0x00;
    private const int HeaderVersion   = 0x04;
    private const int HeaderPartCount = 0x06;
    private const int HeaderSkinCount = 0x08;
    private const int HeaderBoneCount = 0x0A;
    private const int HeaderParts     = 0x10;
    private const int HeaderSkins     = 0x14;
    private const int HeaderBones     = 0x1C;

    private const int SkinStride = 0x0C;
    private const int SkinPart   = 0x02;
    private const int BoneStride = 0x14;
    private const int RestFields = 9;

    private const int RelationSource       = 0x00;
    private const int RelationChannelCount = 0x02;
    private const int RelationBones        = 0x08;

    // Bot: FUN_00838f70 reads *(model+0x38) * 0.001; FUN_00825ee0 leaves 1.0 there when the container
    // has no parameter section.
    private const int   ParameterTranslationScale = 0x20;
    private const float DefaultTranslationScale   = 1.0f;
    private const float TranslationScaleUnit      = 0.001f;

    // Bot: FUN_00825ee0 keeps this at model data +0x30, 1.0 without a parameter section.
    private const int   ParameterPointScale = 0x0C;
    private const float DefaultPointScale   = 1.0f;

    // Bot: 16-byte records: u16 point | placement flags, s16 bone, f32 x3 offset. FUN_008350f0 puts a point on its bone
    // for flags 0 and 0x8000, adds the offset scaled by 10000 / pointScale^2 x translationScale for 0x4000, and leaves
    // it unwritten for 0xC000. It adds the offset after scaling the bone's translation by 1000, so in the bone
    // matrices' own units, which are model units, the offset is a thousandth of that.
    private const int    PointStride            = 0x10;
    private const int    PointBone              = 0x02;
    private const int    PointOffset            = 0x04;
    private const ushort PointNumberMask        = 0x3FFF;
    private const ushort PointPlacementMask     = 0xC000;
    private const ushort PointWithOffset        = 0x4000;
    private const ushort PointUnwritten         = 0xC000;
    private const float  PointOffsetUnits       = 10000.0f;
    private const float  BoneUnitsPerOffsetUnit = 0.001f;

    // Bot: The actor's model data (FUN_00826070) holds the container at +0x6C.
    private const int ActorModelData     = 0x1C4;
    private const int ModelDataContainer = 0x6C;

    // Bot: Null when the model has no CHRDATA file or no skeleton in it (three shared skeletons).
    public static ChrData? ReadFile(ushort modelId)
    {
        (int module, int index) = ModelFileTable.ChrDataFileOf(modelId);
        byte* data = CdFiles.Read(CdFiles.Path(module, index), out _);
        if (data == null) return null;

        try
        {
            return Read((nint)data);
        }
        finally
        {
            NativeMemory.AlignedFree(data);
        }
    }

    public static ChrData? ReadLive(nint actor) => Read(LiveContainer(actor));

    public const int HeaderPartCountOffset = HeaderPartCount;
    public const int HeaderPartsOffset     = HeaderParts;

    // Bot: The live CHRDATA's skeleton header (section 0) with the base its pointers are stored against; 0 without one.
    public static nint LiveSkeletonHeader(nint actor, out uint headerBase, out ushort version)
    {
        nint container = LiveContainer(actor);
        headerBase = 0;
        version    = 0;
        if (*(uint*)(container + ContainerSectionCount) <= SkeletonSection) return 0;

        uint stored = *(uint*)(container + ContainerSections + SkeletonSection * SectionStride);
        if (stored == 0) return 0;

        nint header = container + (int)(stored - *(uint*)(container + ContainerBase));
        headerBase = *(uint*)(header + HeaderBase);
        version    = *(ushort*)(header + HeaderVersion);
        return header;
    }

    private static nint LiveContainer(nint actor) => *(nint*)(*(nint*)(actor + ActorModelData) + ModelDataContainer);

    private static ChrData? Read(nint container)
    {
        uint containerBase = *(uint*)(container + ContainerBase);
        uint sectionCount  = *(uint*)(container + ContainerSectionCount);

        nint Resolve(uint stored) => container + (int)(stored - containerBase);

        (uint Stored, uint Count) Section(int section)
        {
            if (section >= sectionCount) return (0, 0);
            nint record = container + ContainerSections + section * SectionStride;
            return (*(uint*)record, *(uint*)(record + SectionCountField));
        }

        uint skeleton = Section(SkeletonSection).Stored;
        if (skeleton == 0) return null;
        (List<ChrBone> bones, List<ChrPart> parts) = ReadSkeleton(Resolve(skeleton));

        (uint relationSection, uint relationCount) = Section(RelationSection);
        List<ChrRelation> relations = relationSection == 0 ? new() : ReadRelations(Resolve, Resolve(relationSection), relationCount);

        uint parameters = Section(ParameterSection).Stored;
        float translationScale = parameters == 0 ? DefaultTranslationScale : *(float*)(Resolve(parameters) + ParameterTranslationScale);
        float pointScale       = parameters == 0 ? DefaultPointScale       : *(float*)(Resolve(parameters) + ParameterPointScale);

        (uint pointSection, uint pointCount) = Section(PointSection);
        float offsetScale = PointOffsetUnits / (pointScale * pointScale) * translationScale * BoneUnitsPerOffsetUnit;
        List<ChrPoint> points = pointSection == 0 ? new() : ReadPoints(Resolve(pointSection), pointCount, offsetScale);

        return new ChrData(bones, parts, relations, translationScale * TranslationScaleUnit, points);
    }

    // Bot: FFX writes the records in order, so a point listed twice ends where its last record puts it.
    private static List<ChrPoint> ReadPoints(nint records, uint count, float offsetScale)
    {
        SortedDictionary<byte, ChrPoint> byPoint = new();
        for (int index = 0; index < count; index++)
        {
            nint   record    = records + index * PointStride;
            ushort field     = *(ushort*)record;
            int    point     = field & PointNumberMask;
            ushort placement = (ushort)(field & PointPlacementMask);
            if (placement == PointUnwritten || point >= ModelPointReader.PointCount) continue;

            Vector3 offset = placement == PointWithOffset ? *(Vector3*)(record + PointOffset) * offsetScale : Vector3.Zero;
            byPoint[(byte)point] = new ChrPoint((byte)point, *(ushort*)(record + PointBone), offset);
        }

        return new List<ChrPoint>(byPoint.Values);
    }

    // Bot: A bone that is its own parent is the root.
    private static (List<ChrBone>, List<ChrPart>) ReadSkeleton(nint header)
    {
        uint   headerBase = *(uint*)(header + HeaderBase);
        ushort version    = *(ushort*)(header + HeaderVersion);
        ushort partCount  = *(ushort*)(header + HeaderPartCount);
        ushort skinCount  = *(ushort*)(header + HeaderSkinCount);
        ushort boneCount  = *(ushort*)(header + HeaderBoneCount);

        nint Resolve(int field) => header + (int)(*(uint*)(header + field) - headerBase);
        nint parts = Resolve(HeaderParts), skins = Resolve(HeaderSkins), bones = Resolve(HeaderBones);

        List<ChrBone> boneList = new(boneCount);
        for (int bone = 0; bone < boneCount; bone++)
        {
            nint   record = bones + bone * BoneStride;
            ushort parent = *(ushort*)record;
            short[] rest  = new ReadOnlySpan<short>((void*)(record + sizeof(ushort)), RestFields).ToArray();
            boneList.Add(new ChrBone(parent == bone ? (short)-1 : (short)parent, rest));
        }

        HashSet<int> skinned = new();
        for (int skin = 0; skin < skinCount; skin++) skinned.Add(*(ushort*)(skins + skin * SkinStride + SkinPart));

        int partStride = PartStride(version);
        List<ChrPart> partList = new(partCount);
        for (int part = 0; part < partCount; part++) partList.Add(new ChrPart(*(ushort*)(parts + part * partStride), skinned.Contains(part)));

        return (boneList, partList);
    }

    // Bot: The section is an array of pointers, one per source model (FUN_008377a0 relocates them).
    private static List<ChrRelation> ReadRelations(Func<uint, nint> resolve, nint pointers, uint count)
    {
        List<ChrRelation> relations = new((int)count);
        for (int index = 0; index < count; index++)
        {
            nint   table    = resolve(*(uint*)(pointers + index * sizeof(uint)));
            ushort channels = *(ushort*)(table + RelationChannelCount);
            relations.Add(new ChrRelation(*(ushort*)(table + RelationSource), new ReadOnlySpan<ushort>((void*)(table + RelationBones), channels).ToArray()));
        }

        return relations;
    }

    // Bot: FUN_00828be0.
    public static int PartStride(ushort version) => version is > 0x830 and < 0x1314 ? 0x18 : 0x28;
}
