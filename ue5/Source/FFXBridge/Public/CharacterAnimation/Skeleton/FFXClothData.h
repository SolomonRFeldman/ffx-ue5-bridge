#pragma once

#include "CoreMinimal.h"

// Bot: A model's cloth as FFX stores it (CHRDATA section 0 patches and colliders, the .cdf's triangles), carried by an
// 'FXSK' payload. Positions and lengths are in PS2 units, model units x 1000; bones are CHRDATA bones.
struct FFFXClothData
{
    enum class EShape : uint8 { Sphere = 0, Plane = 1, Ellipsoid = 2 };

    // Bot: Ellipsoids reach Radius across Axis and Radius / AxisFactor along it. Centre and Axis are in Bone's frame.
    struct FCollider
    {
        EShape    Shape = EShape::Sphere;
        int32     Bone = INDEX_NONE;
        float     Radius = 0.0f;
        float     AxisFactor = 1.0f;
        FVector3f Centre = FVector3f::ZeroVector;
        FVector3f Axis = FVector3f::ZeroVector;
    };

    // Bot: FFX's type: 1/2 at most Length, 3/4 at least, 5/6 exactly; odd types move B only. A and B count the patch's
    // particles, then its bone points.
    struct FLink
    {
        uint8 Type = 0;
        int32 A = INDEX_NONE;
        int32 B = INDEX_NONE;
        float Length = 0.0f;
    };

    struct FBonePoint
    {
        int32     Bone = INDEX_NONE;
        FVector3f Offset = FVector3f::ZeroVector;
    };

    struct FInfluence
    {
        int32 Bone = INDEX_NONE;
        float Weight = 0.0f;
    };

    // Bot: Particles rest in Bone's (the part's bone) frame, the first Pinned of them pinned. Skin gives the bones FFX
    // poses each with before the cloth runs, none for one that rides Bone. FFX adds Gravity each frame
    // and keeps Retention of each particle's velocity. Its Colliders are ColliderScale times their size; the last Tail
    // particles skip them.
    struct FPatch
    {
        int32 Part = INDEX_NONE;
        int32 Bone = INDEX_NONE;
        float Gravity = 0.0f;
        float Retention = 1.0f;
        float ColliderScale = 1.0f;
        int32 Tail = 0;
        int32 Pinned = 0;
        TArray<FVector3f>  Particles;
        TArray<TArray<FInfluence>> Skin;
        TArray<FBonePoint> BonePoints;
        TArray<int32>      Colliders;
        TArray<FLink>      Links;
        TArray<FIntVector> Triangles;
    };

    // Bot: A mesh segment whose painted vertices ride Patches[Patch]'s triangles: the one FFX tied each vertex to, NoTriangle
    // where it isn't cloth. FFX leaves any other segment rigid.
    struct FSegment
    {
        int32 Mesh = INDEX_NONE;
        int32 Segment = INDEX_NONE;
        int32 Patch = INDEX_NONE;
        TArray<uint16> Triangles;

        static constexpr uint16 NoTriangle = MAX_uint16;
    };

    // Bot: How hard FFX pushes the cloth back as its part moves, up and down against the actor and along the ground.
    float TrailVertical = 0.0f;
    float TrailHorizontal = 0.0f;
    // Bot: The most it multiplies a part's move along the ground by in battle; 0 for no limit.
    float TrailLimit = 0.0f;

    TArray<FCollider> Colliders;
    TArray<FPatch>    Patches;
    TArray<FSegment>  Segments;

    bool IsEmpty() const { return Patches.IsEmpty(); }
};
