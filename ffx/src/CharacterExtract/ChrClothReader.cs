using System;
using System.Collections.Generic;
using System.Numerics;
using System.Runtime.InteropServices;

using Fahrenheit;

namespace FfxUe5;

// Bot: One of a model's cloth colliders: shape 0 sphere, 1 plane, 2 ellipsoid (Radius across Axis, Radius / AxisFactor
// along it). Centre and Axis are in Bone's frame, Centre and Radius in PS2 units (model units x 1000).
internal sealed record ChrClothCollider(byte Shape, ushort Bone, float Radius, float AxisFactor, Vector3 Centre, Vector3 Axis);

// Bot: One of a patch's distance rules, as FUN_00822de0 runs them: type 1/2 at most Length, 3/4 at least, 5/6 exactly;
// odd types move B only, even ones both. A and B count the patch's particles, then its bone points.
internal readonly record struct ChrClothLink(byte Type, ushort A, ushort B, float Length);

// Bot: A point FFX places on Bone each frame, Offset in its frame in PS2 units, for a patch's links to reach.
internal readonly record struct ChrClothBonePoint(ushort Bone, Vector3 Offset);

// Bot: One cloth patch of a part. Particles are rest positions in Bone's (the part's bone) frame, PS2 units, the first
// Pinned of them pinned; Skin gives each one's bones, none when it rides Bone. Triangles index them; a corner FFX doesn't
// simulate is a pinned particle too. FFX adds Gravity (times two, times actor scale) each frame and keeps Retention of each
// particle's velocity. Colliders index the model's colliders, ColliderScale times their size for this patch; the last Tail
// particles skip them.
internal sealed record ChrClothPatch(ushort Part, ushort Index, ushort Bone, float Gravity, float Retention, float ColliderScale, ushort Tail, ushort Pinned,
                                     List<Vector3> Particles, List<List<ChrInfluence>> Skin, List<ChrClothBonePoint> BonePoints, List<ushort> Colliders,
                                     List<ChrClothLink> Links, List<(ushort A, ushort B, ushort C)> Triangles);

// Bot: A mesh segment whose painted vertices ride Patches[Patch]'s triangles: each vertex's, NoTriangle where it isn't cloth.
internal sealed record ChrClothSegment(ushort Mesh, ushort Segment, ushort Patch, List<ushort> Triangles)
{
    public const ushort NoTriangle = 0xFFFF;
}

// Bot: The Trail factors say how hard FFX pushes the cloth back as its part moves, up and down and along the ground;
// TrailLimit is the most it multiplies a part's move by in battle, 0 for no limit.
internal sealed record ChrCloth(float TrailVertical, float TrailHorizontal, float TrailLimit, List<ChrClothCollider> Colliders, List<ChrClothPatch> Patches, List<ChrClothSegment> Segments)
{
    public static readonly ChrCloth None = new(0.0f, 0.0f, 0.0f, new(), new(), new());
}

// Bot: Reads a live model's cloth: its patches and colliders from CHRDATA section 0 (FUN_00822de0), their triangles from the
// actor, where FFX put its .cdf's, and the triangle FFX tied each mesh vertex to (FUN_00827e90).
internal static unsafe class ChrClothReader
{
    // Bot: FUN_00824b40: how many times their size a patch's colliders are, 1.03 but for a few patches and rooms.
    [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
    private delegate float d_ColliderScale(nint actor, int part, uint patch);

    private static readonly CachedCall<d_ColliderScale> _colliderScale = CachedCall<d_ColliderScale>.InFfx(0x424B40);

    // Bot: Set from FFX's table as it makes the actor (FUN_00824f90).
    private const int ActorTrailVertical   = 0x814;
    private const int ActorTrailHorizontal = 0x818;
    private const int ActorTrailLimit      = 0x81C; // Bot: FUN_00824920

    private const ushort SegmentWithoutCloth = 0xFFFF;

    private const int HeaderColliderCount = 0x2C;
    private const int HeaderColliders     = 0x30;
    private const int ColliderStride      = 0x40;
    private const int ColliderRadius      = 0x00;
    private const int ColliderShape       = 0x08;
    private const int ColliderBone        = 0x0A;
    private const int ColliderAxisFactor  = 0x0C;
    private const int ColliderCentre      = 0x10;
    private const int ColliderAxis        = 0x20;

    private const int PartBone          = 0x00;
    private const int PartVertices      = 0x08;
    private const int PartPatchCount    = 0x18;
    private const int PartPatches       = 0x1C;
    private const int ClothPartStride   = 0x28;
    private const int VertexStride      = 6;

    private const int PatchStride        = 0x24;
    private const int PatchPinned        = 0x00;
    private const int PatchGravity       = 0x04;
    private const int PatchParticles     = 0x08;
    private const int PatchLinks         = 0x0C;
    private const int PatchColliderCount = 0x12;
    private const int PatchBonePointCount = 0x13;
    private const int PatchColliders     = 0x14;
    private const int PatchRetention     = 0x18;
    private const int PatchTotal         = 0x1C;
    private const int PatchTail          = 0x1E;
    private const int PatchBonePoints    = 0x20;
    private const int BonePointStride    = 0x20;
    private const int BonePointBone      = 0x10;

    private const int LinkBlockHeader = 0x0C;
    private const int LinkStride      = 0x0C;
    private const int LinkLength      = 0x04;

    private const int ActorParts          = 0x1BC;
    private const int ActorPartStride     = 0x38;
    private const int ActorPartPatches    = 0x2C;
    private const int PatchTriangleCount  = 0x40;
    private const int PatchTriangles      = 0x44;
    private const int TriangleCorners     = 3;

    // Bot: The actor's drawn cloth: its meshes' segments, their vertex counts and, where painted, their paint.
    private const int ActorClothMeshes    = 0x834;
    private const int ClothMeshesBound    = 0x0C;
    private const int ClothMeshCount      = 0x14;
    private const int ClothMeshList       = 0x30;
    private const int MeshSegmentList     = 0x04;
    private const int SegmentVertexCount  = 0x44;
    private const int SegmentPaint        = 0x4C;

    // Bot: FFX's loaded-file records (FUN_00840850): int model, byte kind at +4, its vertices' triangles at +0x20, laid out as
    // the drawn meshes are.
    private const nint LoadedFilesRva     = 0xF02F98;
    private const int  LoadedFileCount    = 100;
    private const int  LoadedFileKind     = 0x04;
    private const int  LoadedFileBinding  = 0x20;
    private const byte ModelFileKind      = 1;
    private const int  BindingMeshList    = 0x04;
    private const int  BindingRecords     = 0x08;
    private const int  BindingStride      = 0x08;
    private const int  BindingTriangle    = 0x02;

    private const int  PatchesPerCode     = 100;

    // Bot: Null with error set when the model has cloth FFX can't be read for; None when it has none.
    public static ChrCloth? ReadLive(nint actor, ushort modelId, List<ExtractedMesh> meshes, out string? error)
    {
        error = null;
        nint header = ChrDataReader.LiveSkeletonHeader(actor, out uint headerBase, out ushort version);
        if (header == 0 || ChrDataReader.PartStride(version) != ClothPartStride) return ChrCloth.None;

        nint Resolve(nint field) => header + (int)(*(uint*)field - headerBase);

        List<ChrClothCollider> colliders = ReadColliders(header, Resolve);
        List<ChrClothPatch> patches = ReadPatches(actor, header, Resolve);
        if (patches.Count == 0) return ChrCloth.None;

        List<ChrClothSegment>? segments = ReadSegments(actor, modelId, meshes, patches, out error);
        if (segments == null) return null;

        return new ChrCloth(*(float*)(actor + ActorTrailVertical), *(float*)(actor + ActorTrailHorizontal), *(float*)(actor + ActorTrailLimit),
                            colliders, patches, segments);
    }

    // Bot: A painted segment that names no patch stays rigid in FFX, as Tidus's field hair does.
    private static List<ChrClothSegment>? ReadSegments(nint actor, ushort modelId, List<ExtractedMesh> meshes, List<ChrClothPatch> patches, out string? error)
    {
        error = null;
        nint drawn   = *(nint*)(actor + ActorClothMeshes);
        nint binding = LoadedBinding(modelId);
        if (drawn == 0 || binding == 0 || *(int*)(drawn + ClothMeshesBound) == 0)
        {
            error = "FFX hasn't tied its mesh to it";
            return null;
        }

        List<ChrClothSegment> clothed = new();
        for (int mesh = 0; mesh < meshes.Count; mesh++)
        {
            for (int segment = 0; segment < meshes[mesh].Segments.Count; segment++)
            {
                ExtractedSkinBinding named = meshes[mesh].Segments[segment];
                if (named.ClothPart == SegmentWithoutCloth) continue;

                int patch = patches.FindIndex(read => read.Part == named.ClothPart && read.Index == named.ClothCode % PatchesPerCode);
                nint drawnSegment = mesh < *(int*)(drawn + ClothMeshCount) ? SegmentOf(*(nint*)(drawn + ClothMeshList + mesh * sizeof(nint)), segment) : 0;
                nint boundSegment = SegmentOf(*(nint*)(binding + BindingMeshList + mesh * sizeof(nint)), segment);
                if (patch < 0 || drawnSegment == 0 || boundSegment == 0 || *(nint*)(drawnSegment + SegmentPaint) == 0) continue;

                int vertexCount = *(int*)(drawnSegment + SegmentVertexCount);
                if (vertexCount != named.VertexCount)
                {
                    error = $"FFX tied {vertexCount} vertices of mesh {mesh} segment {segment}, which has {named.VertexCount}";
                    return null;
                }

                nint records = *(nint*)(boundSegment + BindingRecords);
                List<ushort> triangles = new(vertexCount);
                for (int vertex = 0; vertex < vertexCount; vertex++) triangles.Add(*(ushort*)(records + vertex * BindingStride + BindingTriangle));
                clothed.Add(new ChrClothSegment((ushort)mesh, (ushort)segment, (ushort)patch, triangles));
            }
        }
        return clothed;
    }

    private static nint SegmentOf(nint mesh, int segment) => mesh == 0 ? 0 : *(nint*)(mesh + MeshSegmentList + segment * sizeof(nint));

    private static List<ChrClothCollider> ReadColliders(nint header, Func<nint, nint> resolve)
    {
        List<ChrClothCollider> colliders = new();
        uint count = *(uint*)(header + HeaderColliderCount);
        if (count == 0) return colliders;

        nint records = resolve(header + HeaderColliders);
        for (int index = 0; index < count; index++)
        {
            nint record = records + index * ColliderStride;
            colliders.Add(new ChrClothCollider((byte)*(short*)(record + ColliderShape), *(ushort*)(record + ColliderBone),
                                               *(float*)(record + ColliderRadius), *(float*)(record + ColliderAxisFactor),
                                               *(Vector3*)(record + ColliderCentre), *(Vector3*)(record + ColliderAxis)));
        }
        return colliders;
    }

    private static List<ChrClothPatch> ReadPatches(nint actor, nint header, Func<nint, nint> resolve)
    {
        List<ChrClothPatch> patches = new();

        ushort partCount = *(ushort*)(header + ChrDataReader.HeaderPartCountOffset);
        nint parts = resolve(header + ChrDataReader.HeaderPartsOffset);
        for (int part = 0; part < partCount; part++)
        {
            nint record = parts + part * ClothPartStride;
            ushort patchCount = *(ushort*)(record + PartPatchCount);
            if (patchCount == 0) continue;

            nint vertices = resolve(record + PartVertices);
            nint array    = resolve(record + PartPatches);
            Dictionary<int, List<ChrInfluence>> skin = ChrPartSkinReader.Read(header, resolve, part);
            for (int index = 0; index < patchCount; index++)
            {
                patches.Add(ReadPatch(array + index * PatchStride, (ushort)part, (ushort)index, *(ushort*)(record + PartBone),
                                      _colliderScale.Function(actor, part, (uint)index), vertices, skin,
                                      ReadTriangles(actor, part, index), resolve));
            }
        }
        return patches;
    }

    private static ChrClothPatch ReadPatch(nint patch, ushort part, ushort index, ushort bone, float colliderScale, nint vertices,
                                           Dictionary<int, List<ChrInfluence>> skin, List<VertexTriangle> triangles, Func<nint, nint> resolve)
    {
        ReadOnlySpan<ushort> simulated = new((void*)resolve(patch + PatchParticles), *(short*)(patch + PatchTotal));
        List<ushort> vertexOfParticle = CornersOutside(simulated, triangles);
        int added = vertexOfParticle.Count;
        vertexOfParticle.AddRange(simulated);

        List<Vector3> particles = new(vertexOfParticle.Count);
        List<List<ChrInfluence>> influences = new(vertexOfParticle.Count);
        Dictionary<ushort, ushort> particleByVertex = new();
        foreach (ushort vertexIndex in vertexOfParticle)
        {
            short* vertex = (short*)(vertices + vertexIndex * VertexStride);
            particleByVertex.TryAdd(vertexIndex, (ushort)particles.Count);
            particles.Add(new Vector3(vertex[0], vertex[1], vertex[2]));
            influences.Add(skin.TryGetValue(vertexIndex, out List<ChrInfluence>? placed) ? placed : new());
        }

        sbyte bonePointCount = *(sbyte*)(patch + PatchBonePointCount);
        List<ChrClothBonePoint> bonePoints = new();
        if (bonePointCount > 0)
        {
            nint points = resolve(patch + PatchBonePoints);
            for (int point = 0; point < bonePointCount; point++)
            {
                nint record = points + point * BonePointStride;
                bonePoints.Add(new ChrClothBonePoint(*(ushort*)(record + BonePointBone), *(Vector3*)record));
            }
        }

        sbyte colliderCount = *(sbyte*)(patch + PatchColliderCount);
        List<ushort> colliders = new();
        if (colliderCount > 0)
        {
            nint list = resolve(patch + PatchColliders);
            for (int collider = 0; collider < colliderCount; collider++) colliders.Add(*(ushort*)(list + collider * sizeof(short)));
        }

        return new ChrClothPatch(part, index, bone, *(float*)(patch + PatchGravity), *(float*)(patch + PatchRetention), colliderScale,
                                 *(ushort*)(patch + PatchTail), (ushort)(*(ushort*)(patch + PatchPinned) + added), particles, influences, bonePoints, colliders,
                                 ReadLinks(resolve(patch + PatchLinks), added),
                                 triangles.ConvertAll(corners => (particleByVertex[corners.A], particleByVertex[corners.B], particleByVertex[corners.C])));
    }

    private static List<ushort> CornersOutside(ReadOnlySpan<ushort> simulated, List<VertexTriangle> triangles)
    {
        List<ushort> outside = new();
        foreach (VertexTriangle triangle in triangles)
        {
            foreach (ushort corner in (ReadOnlySpan<ushort>)[triangle.A, triangle.B, triangle.C])
            {
                if (!simulated.Contains(corner) && !outside.Contains(corner)) outside.Add(corner);
            }
        }
        return outside;
    }

    // Bot: FirstParticle is where FFX's own particles start in the patch's.
    private static List<ChrClothLink> ReadLinks(nint block, int firstParticle)
    {
        List<ChrClothLink> links = new();
        for (short type = *(short*)block; type != 0; type = *(short*)block)
        {
            short count = *(short*)(block + sizeof(short));
            nint entries = block + LinkBlockHeader;
            for (int link = 0; link < count; link++)
            {
                nint entry = entries + link * LinkStride;
                links.Add(new ChrClothLink((byte)type, (ushort)(*(ushort*)entry + firstParticle), (ushort)(*(ushort*)(entry + sizeof(short)) + firstParticle),
                                           *(float*)(entry + LinkLength)));
            }
            block = entries + count * LinkStride;
        }
        return links;
    }

    private static nint LoadedBinding(ushort modelId)
    {
        nint* records = FhUtil.ptr_at<nint>(LoadedFilesRva);
        for (int index = 0; index < LoadedFileCount; index++)
        {
            nint record = records[index];
            nint binding = *(nint*)(record + LoadedFileBinding);
            if (binding != 0 && *(int*)record == modelId && *(byte*)(record + LoadedFileKind) == ModelFileKind) return binding;
        }
        return 0;
    }

    // Bot: Triangles name PS2 vertices of the part, in a few models (c102, c104, m248, n070...) some the patch doesn't simulate.
    private static List<VertexTriangle> ReadTriangles(nint actor, int part, int patch)
    {
        List<VertexTriangle> triangles = new();
        nint patches = *(nint*)(*(nint*)(actor + ActorParts) + part * ActorPartStride + ActorPartPatches);
        nint live    = patches == 0 ? 0 : *(nint*)(patches + patch * sizeof(nint));
        if (live == 0) return triangles;

        ushort* corners = *(ushort**)(live + PatchTriangles);
        int count = *(short*)(live + PatchTriangleCount);
        for (int triangle = 0; triangle < count; triangle++, corners += TriangleCorners) triangles.Add(new VertexTriangle(corners[0], corners[1], corners[2]));
        return triangles;
    }

    private readonly record struct VertexTriangle(ushort A, ushort B, ushort C);
}
