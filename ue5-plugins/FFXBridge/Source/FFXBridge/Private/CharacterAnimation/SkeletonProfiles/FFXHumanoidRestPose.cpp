#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidRestPose.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"

namespace
{
    // Bot: Turns Root and every joint below it about Pivot; FXSK parents precede children.
    void RotateSubtree(const TArray<FFFXSkeletonJoint>& FfxJoints, int32 Root, const FVector& Pivot, const FQuat& Rotation, TArray<FMatrix>& World)
    {
        const FMatrix About = FTranslationMatrix(-Pivot) * FQuatRotationMatrix(Rotation) * FTranslationMatrix(Pivot);

        TBitArray<> InSubtree(false, FfxJoints.Num());
        for (int32 Joint = Root; Joint < FfxJoints.Num(); ++Joint)
        {
            const int32 Parent = FfxJoints[Joint].ParentIndex;
            if (Joint != Root && (Parent == INDEX_NONE || !InSubtree[Parent])) continue;
            InSubtree[Joint] = true;
            World[Joint] = World[Joint] * About;
        }
    }

    // Bot: Rests a hand rolled about its forearm so the index sits straight forward (-z) of the
    // middle, as every party member but Wakka binds it (he binds 90 degrees off and his clips roll
    // it back).
    void AlignHandRoll(const TArray<FFFXSkeletonJoint>& FfxJoints, int32 Lowerarm, int32 Hand, int32 Index, int32 Middle, TArray<FMatrix>& World)
    {
        const FVector Wrist   = World[Hand].GetOrigin();
        const FVector Forearm = (Wrist - World[Lowerarm].GetOrigin()).GetSafeNormal();

        const auto AcrossForearm = [&Forearm](const FVector& V) { return V - Forearm * (V | Forearm); };
        const FVector Forward = AcrossForearm(FVector(0, 0, -1));
        const FVector Across  = AcrossForearm(World[Index].GetOrigin() - World[Middle].GetOrigin());
        const double  Roll    = FMath::Atan2((Forward ^ Across) | Forearm, Forward | Across);

        RotateSubtree(FfxJoints, Hand, Wrist, FQuat(Forearm, -Roll), World);
    }
}

void FFXHumanoidRestPose::Normalize(const TArray<FFFXSkeletonJoint>& FfxJoints, const TMap<FName, int32>& JointByLabel, TArray<FMatrix>& World)
{
    for (const TCHAR* Side : { TEXT("_l"), TEXT("_r") })
    {
        const auto Find = [&JointByLabel, Side](const TCHAR* Label)
        {
            const int32* Joint = JointByLabel.Find(FName(FString(Label) + Side));
            return Joint ? *Joint : INDEX_NONE;
        };
        const int32 Lowerarm = Find(TEXT("ffx_lowerarm")), Hand = Find(TEXT("ffx_hand"));
        const int32 Index = Find(TEXT("ffx_index_01")), Middle = Find(TEXT("ffx_middle_01"));
        if (Hand != INDEX_NONE && Index != INDEX_NONE && Middle != INDEX_NONE) AlignHandRoll(FfxJoints, Lowerarm, Hand, Index, Middle, World);
    }
}

FQuat FFXHumanoidRestPose::StraightMittenRotation(const TArray<FMatrix>& World, int32 HandJoint, int32 MittenJoint)
{
    const FTransform Hand   = FFXModelBasis::ToUnreal(World[HandJoint]);
    const FTransform Mitten = FFXModelBasis::ToUnreal(World[MittenJoint]);

    const FVector HandAxis = Hand.InverseTransformVectorNoScale((Mitten.GetLocation() - Hand.GetLocation()).GetSafeNormal());
    FQuat Swing, Twist;
    (Hand.GetRotation().Inverse() * Mitten.GetRotation()).ToSwingTwist(HandAxis, Swing, Twist);
    return Hand.GetRotation() * Twist;
}
