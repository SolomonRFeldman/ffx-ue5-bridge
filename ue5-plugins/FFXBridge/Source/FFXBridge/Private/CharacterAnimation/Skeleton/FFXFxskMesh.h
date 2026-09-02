#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

namespace FFXFxsk
{
    struct FReader;

    // Bot: One mesh record of an FXSK: the joint slice its skinned segments index (empty for a rigid mesh)
    // and each segment's model part (its m_modeIndex), plus, when decoded, the segments' geometry in FFX
    // model space for a skinned mesh, or in its part's bone space for a rigid one.
    struct FMesh
    {
        TArray<FFFXSkeletonJoint> Joints;
        TArray<int32>             SegmentModes;
        TArray<FFFXMeshSegment>   Segments;

        bool IsRigid() const { return Joints.IsEmpty(); }

        void Read(FReader& Reader, bool bDecodeGeometry);
    };
}
