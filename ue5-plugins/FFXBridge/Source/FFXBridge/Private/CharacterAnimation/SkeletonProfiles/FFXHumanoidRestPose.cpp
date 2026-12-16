#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidRestPose.h"

#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/SkeletonProfiles/FFXHumanoidSpineFillers.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSourceSkeleton.h"

namespace
{
    // Bot: The stance chain, pelvis-side first; each bone but the head is a link aimed at the chain bone after it.
    // The half-turning filler rests on ffx_spine_01, so it heads the chain and ffx_spine_01 turns with it.
    const TCHAR* const StanceChain[] = { FFXHumanoidSpineFillers::Half, TEXT("ffx_spine_02"), TEXT("ffx_neck_01"), TEXT("ffx_neck_02"), TEXT("ffx_head") };
    constexpr int32 StanceLinks = UE_ARRAY_COUNT(StanceChain) - 1;

    bool FindStanceChain(const FFFXSourceSkeleton& Skeleton, TArray<int32>& Chain, FString& Error)
    {
        for (const TCHAR* Bone : StanceChain)
        {
            Chain.Add(Skeleton.FindBone(Bone));
            if (Chain.Last() == INDEX_NONE)
            {
                Error = FString::Printf(TEXT("no %s for a stance"), Bone);
                return false;
            }
        }
        return true;
    }

    // Bot: Rigs orient a head joint their own way, so its facing is whichever axis points most forward, kept to its
    // tilt up or down.
    FVector FacingOf(const FQuat& Rotation)
    {
        FVector Facing = FVector::ZeroVector;
        for (const FVector& Axis : { FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector })
        {
            for (const double Sign : { 1.0, -1.0 })
            {
                const FVector Turned = Rotation.RotateVector(Axis * Sign);
                if (Turned.Y > Facing.Y) Facing = Turned;
            }
        }
        return FVector(0.0, Facing.Y, Facing.Z).GetSafeNormal();
    }

    // Bot: The skeleton's rest in component space, whose stance bones can be turned while every other bone stays put.
    class FStanceRest
    {
    public:
        FStanceRest(const FFFXSourceSkeleton& Skeleton, int32 Head)
            : Skeleton(Skeleton)
        {
            const int32 Count = Skeleton.Bones.Num();
            Component.SetNum(Count);
            Moves.Init(false, Count);
            for (int32 Bone = Head; Bone != INDEX_NONE; Bone = Skeleton.Bones[Bone].ParentIndex) Moves[Bone] = true;
            for (int32 Bone = 0; Bone < Count; ++Bone)
            {
                const int32 Parent = Skeleton.Bones[Bone].ParentIndex;
                Component[Bone] = Parent != INDEX_NONE ? Skeleton.Bones[Bone].RestLocal * Component[Parent] : Skeleton.Bones[Bone].RestLocal;
                // Bot: Parents precede children, so a bone past the head with a moving parent at or past it is on the head.
                if (Bone > Head && Parent >= Head && Moves[Parent]) Moves[Bone] = true;
            }
        }

        FQuat Rotation(int32 Bone) const { return Component[Bone].GetRotation(); }

        // Bot: Where Chain's Link aims. A padded bone sits on its parent, so a link aims at the next chain bone with a place
        // of its own; false, naming the link, if none has.
        bool LinkDirection(TConstArrayView<int32> Chain, int32 Link, FVector& Out, FString& Error) const
        {
            for (int32 Next = Link + 1; Next < Chain.Num(); ++Next)
            {
                const FVector Along = Component[Chain[Next]].GetLocation() - Component[Chain[Link]].GetLocation();
                if (Along.IsNearlyZero(0.01)) continue;
                Out = Along.GetSafeNormal();
                return true;
            }
            Error = FString::Printf(TEXT("%s has no length to the head"), StanceChain[Link]);
            return false;
        }

        // Bot: Turns Root and the stance bones below it (the chain to the head, and all on the head) about Root.
        void Turn(int32 Root, const FQuat& Rotation)
        {
            const FVector Pivot = Component[Root].GetLocation();
            TBitArray<> Below(false, Component.Num());
            for (int32 Bone = Root; Bone < Component.Num(); ++Bone)
            {
                const int32 Parent = Skeleton.Bones[Bone].ParentIndex;
                if (Bone != Root && (Parent == INDEX_NONE || !Below[Parent])) continue;
                Below[Bone] = true;
                if (!Moves[Bone]) continue;

                Component[Bone].SetLocation(Pivot + Rotation.RotateVector(Component[Bone].GetLocation() - Pivot));
                Component[Bone].SetRotation((Rotation * Component[Bone].GetRotation()).GetNormalized());
            }
        }

        // Bot: Turns Bone alone, leaving every joint where it is.
        void TurnInPlace(int32 Bone, const FQuat& Rotation) { Component[Bone].SetRotation((Rotation * Component[Bone].GetRotation()).GetNormalized()); }

        void WriteRest(FFFXSourceSkeleton& Out) const
        {
            for (int32 Bone = 0; Bone < Component.Num(); ++Bone)
            {
                const int32 Parent = Out.Bones[Bone].ParentIndex;
                Out.Bones[Bone].RestLocal = Parent != INDEX_NONE ? Component[Bone].GetRelativeTransform(Component[Parent]) : Component[Bone];
            }
        }

    private:
        const FFFXSourceSkeleton& Skeleton;
        TArray<FTransform> Component;
        TBitArray<> Moves;
    };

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

bool FFXHumanoidRestPose::MeasureStance(const FFFXSourceSkeleton& Reference, FFFXHumanoidStance& Out, FString& Error)
{
    TArray<int32> Chain;
    if (!FindStanceChain(Reference, Chain, Error)) return false;

    const FStanceRest Rest(Reference, Chain.Last());
    Out.LinkDirections.Reset();
    for (int32 Link = 0; Link < StanceLinks; ++Link)
    {
        if (!Rest.LinkDirection(Chain, Link, Out.LinkDirections.AddDefaulted_GetRef(), Error)) return false;
    }
    Out.HeadFacing = FacingOf(Rest.Rotation(Chain.Last()));
    return true;
}

bool FFXHumanoidRestPose::ConformStance(FFFXSourceSkeleton& Skeleton, const FFFXHumanoidStance& Stance, double CollarbonesForward, FString& Error)
{
    if (Stance.LinkDirections.Num() != StanceLinks)
    {
        Error = FString::Printf(TEXT("the reference stance has %d links, not %d; recompile the Animation Blueprint"), Stance.LinkDirections.Num(), StanceLinks);
        return false;
    }

    TArray<int32> Chain;
    if (!FindStanceChain(Skeleton, Chain, Error)) return false;

    const int32 Head = Chain.Last();
    FStanceRest Rest(Skeleton, Head);
    for (int32 Link = 0; Link < StanceLinks; ++Link)
    {
        FVector Own;
        if (!Rest.LinkDirection(Chain, Link, Own, Error)) return false;
        Rest.Turn(Chain[Link], FQuat::FindBetweenVectors(Own, Stance.LinkDirections[Link]));
    }

    Rest.Turn(Head, FQuat::FindBetweenVectors(FacingOf(Rest.Rotation(Head)), Stance.HeadFacing));

    const FQuat LeftBack(FVector::ZAxisVector, -FMath::DegreesToRadians(CollarbonesForward));
    if (const int32 Left = Skeleton.FindBone(TEXT("ffx_clavicle_l")); Left != INDEX_NONE) Rest.TurnInPlace(Left, LeftBack);
    if (const int32 Right = Skeleton.FindBone(TEXT("ffx_clavicle_r")); Right != INDEX_NONE) Rest.TurnInPlace(Right, LeftBack.Inverse());
    Rest.WriteRest(Skeleton);
    return true;
}
