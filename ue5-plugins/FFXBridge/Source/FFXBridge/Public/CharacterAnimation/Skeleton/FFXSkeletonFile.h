#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXModelPoint.h"

// Bot: CHRDATA bone N, named SkeletonNode_N. Poses are parent-relative, row-vector, FFX model units.
// BindLocal is the skinned mesh's bind where one carries the joint, else RestLocal; RestLocal is the pose
// FFX holds until a clip writes the bone.
struct FFFXSkeletonJoint
{
    FString Name;
    int32   ParentIndex = INDEX_NONE;
    FMatrix BindLocal = FMatrix::Identity;
    FMatrix RestLocal = FMatrix::Identity;
    // Bot: CHRDATA's stored rest: rotation xyz in centidegrees, translation xyz in thousandths, scale in 4096ths.
    int16   RestFields[9] = {};
    bool    bWeighted = false;
    bool    bInSkinnedMesh = false;
};

// Bot: How a model plays another model's clips (CHRDATA section 4): clip bone c drives JointByChannel[c],
// or nothing for INDEX_NONE.
struct FFFXClipRelation
{
    uint16 SourceModel = 0;
    TArray<int32> JointByChannel;
};

// Bot: Where FFX puts one of a model's points (CHRDATA section 2, FUN_008350f0): Offset, in FFX model units, in
// Joint's frame.
struct FFFXSkeletonPoint
{
    EFFXModelPoint Point = EFFXModelPoint::Root;
    int32 Joint = INDEX_NONE;
    FVector Offset = FVector::ZeroVector;
};

// Bot: An FFX model as FFX animates it: its joints, the models whose clips it plays besides its own,
// the factor taking clip translation channels to model units (FUN_00838f70), and the points its CHRDATA places.
struct FFXBRIDGE_API FFFXModelSkeleton
{
    uint16 ModelId = 0;
    TArray<FFFXSkeletonJoint> Joints;
    TArray<FFFXClipRelation>  Relations;
    double TranslationFactor = 0.0;
    TArray<FFFXSkeletonPoint> Points;

    // Bot: Per joint, the bone of ClipOwner's clip that drives it, or INDEX_NONE. Own clips map bone to
    // joint (FUN_00839980), another model's through its relation (FUN_00838f70); FFX plays no others.
    TArray<int32> BindClip(uint16 ClipOwner, int32 ClipBoneCount) const;

    // Bot: Its own id, then each related model's.
    TArray<uint16> ClipOwners() const;

    TArray<FMatrix> RestLocals() const;
};

// Bot: Names one segment of a model as FFX draws it: its mesh's index in the 'FXSK' payload and its index within
// that mesh.
struct FFFXSegmentId
{
    uint16 Mesh    = 0;
    uint16 Segment = 0;

    bool operator==(const FFFXSegmentId& Other) const { return Mesh == Other.Mesh && Segment == Other.Segment; }
    friend uint32 GetTypeHash(const FFFXSegmentId& Id) { return uint32(Id.Mesh) << 16 | Id.Segment; }
};

// Bot: One segment of an FFX mesh in its bind pose, in FFX model space. Each vertex names up to four
// joints by index into the skeleton, with matching weights. Indices is a triangle list. UVs are zero
// for a model that declares none. ClothFree is empty where FFX runs no cloth on the segment, else true for
// each vertex its cloth moves.
struct FFFXMeshSegment
{
    TArray<FVector3f>   Positions;
    TArray<FVector3f>   Normals;
    TArray<FVector2f>   UVs;
    TArray<FIntVector4> Joints;
    TArray<FVector4f>   Weights;
    TArray<uint16>      Indices;
    TArray<bool>        ClothFree;

    FFFXSegmentId Id;
};

// Bot: Reads an 'FXSK' v5 payload: a file from the mod's dev dump (DevDumpModule), or a geometry-free
// entry from its skeleton store (ActorSkeletonMirror). Both carry the same model, so the editor and
// runtime build the same skeleton.
class FFXBRIDGE_API FFFXSkeletonFile
{
public:
    // Bot: The skeleton alone from a payload in memory; vertex data is skipped. Label names the
    // payload in errors.
    static bool ParseSkeleton(const TArray<uint8>& Bytes, const FString& Label, FFFXModelSkeleton& Out, FString& Error);

    // Bot: The skeleton and every part of the model as segments on it, as FFX places each
    // (FUN_0082fe00): a skinned mesh as skinned, a rigid one wholly on its part's bone.
    static bool ReadModel(const FString& Path, FFFXModelSkeleton& OutSkeleton, TArray<FFFXMeshSegment>& OutSegments, FString& Error);

    // Bot: ReadModel from a payload in memory, such as the mod's realized store. Label names it in errors.
    static bool ParseModel(const TArray<uint8>& Bytes, const FString& Label, FFFXModelSkeleton& OutSkeleton, TArray<FFFXMeshSegment>& OutSegments, FString& Error);

    // Bot: FFFXModelSkeleton::ClipOwners from a dump file, reading only its leading CHRDATA.
    static bool ReadClipOwners(const FString& Path, TArray<uint16>& OutOwners, FString& Error);

    // Bot: Each joint's bind pose in FFX model space, composed down the hierarchy.
    static TArray<FMatrix> BindWorldPoses(const TArray<FFFXSkeletonJoint>& Joints);

    // Bot: N from 'SkeletonNode_N', or INDEX_NONE for any other name.
    static int32 SkeletonNodeIndex(const FString& JointName);
};
