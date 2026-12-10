#include "CharacterAnimation/Face/FFXFaceRig.h"

#include "ActorReplacement/FFXModelPath.h"
#include "Algo/Count.h"
#include "CharacterAnimation/Skeleton/FFXBoneLocal.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"

namespace
{
    struct FRange
    {
        int32 Min;
        int32 Max;
        bool Contains(int32 Value) const { return Min <= Value && Value <= Max; }
    };

    // Bot: Where a role's joint rests relative to its parent, in CHRDATA's thousandths. X is unsigned: its sign names the
    // side, positive being the character's left.
    struct FRestBox
    {
        FRange X, Y, Z;
        bool Contains(const FIntVector& Offset) const { return X.Contains(FMath::Abs(Offset.X)) && Y.Contains(Offset.Y) && Z.Contains(Offset.Z); }
    };

    // Bot: Spans every close-up's face block: the rest offsets of c101-c108, c121 and c122, with room to spare.
    // ue5-tools/face-calibration/ffx_face.py finds the same joints by the same boxes; change both together.
    constexpr FRestBox BrowInnerBox = { { 150, 260 }, { -260, -60 },  { -300, 20 } };
    constexpr FRestBox BrowOuterBox = { { 400, 620 }, { -200, -90 },  { -20, 60 } };
    constexpr FRestBox UpperLidBox  = { { 250, 440 }, { -20, 24 },    { -760, -600 } };
    constexpr FRestBox LowerLidBox  = { { 250, 440 }, { 25, 60 },     { -880, -680 } };
    constexpr FRestBox CornerBox    = { { 80, 200 },  { 520, 700 },   { -770, -690 } };
    constexpr int32 MinFaceRootChildren = 16;
    constexpr int32 MinJawForward = 100;
    constexpr int32 MinLowerLipForward = 400;
    constexpr int32 MaxLowerLipHeight = -600;
    // Bot: An eye rests turned -90 degrees about Y, at its socket.
    constexpr int16 EyeRestYaw = -9000;

    class FRigSearch
    {
    public:
        explicit FRigSearch(const FFFXModelSkeleton& InModel)
            : Model(InModel)
        {
            Children.SetNum(Model.Joints.Num());
            for (int32 Joint = 0; Joint < Model.Joints.Num(); ++Joint)
            {
                const int32 Parent = Model.Joints[Joint].ParentIndex;
                if (Children.IsValidIndex(Parent)) Children[Parent].Add(Joint);
            }
        }

        int32 FindFaceRoot() const
        {
            int32 Found = INDEX_NONE;
            for (int32 Joint = 0; Joint < Children.Num(); ++Joint)
            {
                if (Children[Joint].Num() < MinFaceRootChildren || CountIn(Children[Joint], BrowInnerBox) != 2) continue;
                if (Found != INDEX_NONE) return INDEX_NONE;
                Found = Joint;
            }
            return Found;
        }

        void Label(int32 FaceRoot, TStaticArray<int32, static_cast<int32>(EFFXFaceRole::Count)>& JointByRole) const
        {
            auto Assign = [&JointByRole](EFFXFaceRole Role, int32 Joint) { JointByRole[static_cast<int32>(Role)] = Joint; };
            TMap<bool, int32> SocketBySide;

            for (const int32 Joint : Children[FaceRoot])
            {
                const FIntVector At = Offset(Joint);
                if (BrowInnerBox.Contains(At))      Assign(Sided(EFFXFaceRole::BrowInnerL, At), Joint);
                else if (BrowOuterBox.Contains(At)) Assign(Sided(EFFXFaceRole::BrowOuterL, At), Joint);
                else if (LowerLidBox.Contains(At))  Assign(Sided(EFFXFaceRole::LowerLidL, At), Joint);

                for (const int32 Eye : Children[Joint])
                {
                    if (At.X == 0 || !IsEyeAtRest(Eye)) continue;
                    Assign(Sided(EFFXFaceRole::EyeL, At), Eye);
                    SocketBySide.Add(At.X > 0, Joint);
                }
            }

            for (const TPair<bool, int32>& Socket : SocketBySide)
            {
                const int32 Lid = FindUpperLid(FaceRoot, Socket.Value, Socket.Key);
                if (Lid != INDEX_NONE) Assign(Socket.Key ? EFFXFaceRole::UpperLidL : EFFXFaceRole::UpperLidR, Lid);
            }

            const int32 Jaw = FindJaw(FaceRoot);
            if (Jaw == INDEX_NONE) return;
            Assign(EFFXFaceRole::Jaw, Jaw);
            for (const int32 Lip : Children[Jaw])
            {
                const FIntVector At = Offset(Lip);
                if (At.X == 0 && At.Y >= MinLowerLipForward && At.Z <= MaxLowerLipHeight) Assign(EFFXFaceRole::LowerLip, Lip);
            }

            // Bot: The mouth corners hang under the face root, or under a joint at its origin (c103, c107, c108).
            TArray<int32> CornerParents = { FaceRoot };
            for (const int32 Joint : Children[FaceRoot])
            {
                if (Offset(Joint) == FIntVector::ZeroValue) CornerParents.Add(Joint);
            }
            for (const int32 Parent : CornerParents)
            {
                for (const int32 Corner : Children[Parent])
                {
                    if (CornerBox.Contains(Offset(Corner))) Assign(Sided(EFFXFaceRole::CornerL, Offset(Corner)), Corner);
                }
            }
        }

    private:
        FIntVector Offset(int32 Joint) const
        {
            const int16* Rest = Model.Joints[Joint].RestFields;
            return FIntVector(Rest[3], Rest[4], Rest[5]);
        }

        bool IsEyeAtRest(int32 Joint) const
        {
            const int16* Rest = Model.Joints[Joint].RestFields;
            return Rest[0] == 0 && Rest[1] == EyeRestYaw && Rest[2] == 0 && Offset(Joint) == FIntVector::ZeroValue;
        }

        static EFFXFaceRole Sided(EFFXFaceRole Left, const FIntVector& At)
        {
            return static_cast<EFFXFaceRole>(static_cast<int32>(Left) + (At.X > 0 ? 0 : 1));
        }

        int32 CountIn(const TArray<int32>& Joints, const FRestBox& Box) const
        {
            return Algo::CountIf(Joints, [&](int32 Joint) { return Box.Contains(Offset(Joint)); });
        }

        // Bot: Some faces keep a second lid joint beside the real one (c101 at z -656, c102 at x 314, c105 at z -656, skinning
        // nothing): the real one skins the lid, sits level with the eye socket, and carries the lid's tip where it has one.
        int32 FindUpperLid(int32 FaceRoot, int32 Socket, bool bLeft) const
        {
            auto IsBetter = [&](int32 Joint, int32 Than)
            {
                const int32 Gap = FMath::Abs(Offset(Joint).Z - Offset(Socket).Z), ThanGap = FMath::Abs(Offset(Than).Z - Offset(Socket).Z);
                return Gap != ThanGap ? Gap < ThanGap : Children[Joint].Num() > Children[Than].Num();
            };

            int32 Best = INDEX_NONE;
            for (const int32 Joint : Children[FaceRoot])
            {
                const FIntVector At = Offset(Joint);
                if (Joint == Socket || (At.X > 0) != bLeft || !UpperLidBox.Contains(At) || !Model.Joints[Joint].bWeighted) continue;
                if (Best == INDEX_NONE || IsBetter(Joint, Best)) Best = Joint;
            }
            return Best;
        }

        // Bot: The midline joint ahead of the face root that carries the most: the jaw, its lip, teeth and tongue.
        int32 FindJaw(int32 FaceRoot) const
        {
            int32 Best = INDEX_NONE;
            for (const int32 Joint : Children[FaceRoot])
            {
                const FIntVector At = Offset(Joint);
                if (At.X != 0 || At.Y <= MinJawForward || Children[Joint].Num() < 2) continue;
                if (Best == INDEX_NONE || Children[Joint].Num() > Children[Best].Num()) Best = Joint;
            }
            return Best;
        }

        const FFFXModelSkeleton& Model;
        TArray<TArray<int32>> Children;
    };

    FMatrix RestRotation(const FFFXSkeletonJoint& Joint)
    {
        const auto Radians = [&Joint](int32 Axis) { return FMath::DegreesToRadians(Joint.RestFields[Axis] / 100.0); };
        return FFXBoneLocal::Compose(FVector(Radians(0), Radians(1), Radians(2)), FVector::ZeroVector, FVector::OneVector);
    }
}

FFFXFaceRig FFFXFaceRig::Find(const FFFXModelSkeleton& Model)
{
    FFFXFaceRig Rig;
    const FRigSearch Search(Model);
    Rig.FaceRoot = Search.FindFaceRoot();
    if (!Rig.IsFound()) return Rig;

    Search.Label(Rig.FaceRoot, Rig.JointByRole);
    for (int32 Role = 0; Role < RoleCount; ++Role)
    {
        const int32 Joint = Rig.JointByRole[Role];
        if (Joint == INDEX_NONE) continue;
        Rig.RestByRole[Role] = RestRotation(Model.Joints[Joint]);
        Rig.RestInFaceByRole[Role] = FMatrix::Identity;
        for (int32 Link = Joint; Link != Rig.FaceRoot; Link = Model.Joints[Link].ParentIndex)
        {
            Rig.RestInFaceByRole[Role] = Rig.RestInFaceByRole[Role] * RestRotation(Model.Joints[Link]);
        }
    }

    const TArray<FMatrix> BindWorld = FFFXSkeletonFile::BindWorldPoses(Model.Joints);
    FMatrix FaceAxes = BindWorld[Rig.FaceRoot];
    Rig.FaceRootScale = FaceAxes.GetScaleVector();
    FaceAxes.RemoveScaling();
    const FMatrix ModelToFace = FaceAxes.Inverse();

    const int32 EyeL = Rig.JointOf(EFFXFaceRole::EyeL);
    Rig.EyeSpacing = EyeL == INDEX_NONE ? 0.0 : 2.0 * FMath::Abs(ModelToFace.TransformPosition(BindWorld[Model.Joints[EyeL].ParentIndex].GetOrigin()).X);
    if (Rig.EyeSpacing <= UE_KINDA_SMALL_NUMBER)
    {
        UE_LOG(LogTemp, Error, TEXT("[ffx-face] %s's face has no left eye socket to measure it by"), *FFXModelPath::Describe(Model.ModelId));
        return FFFXFaceRig();
    }

    for (int32 Role = 0; Role < RoleCount; ++Role)
    {
        const int32 Joint = Rig.JointByRole[Role];
        if (Joint != INDEX_NONE) Rig.JointFromFaceByRole[Role] = FaceAxes * BindWorld[Joint].Inverse();
    }
    return Rig;
}

double FFFXFaceRig::Turn(EFFXFaceRole Role, EFFXFaceTurn Axis, const FMatrix& PosedLocal) const
{
    const int32 Index = static_cast<int32>(Role);
    const FMatrix& RestInFace = RestInFaceByRole[Index];
    FMatrix Posed = PosedLocal;
    Posed.RemoveScaling();
    const FMatrix R = RestInFace.GetTransposed() * Posed * RestByRole[Index].GetTransposed() * RestInFace;
    return Axis == EFFXFaceTurn::Rx ? FMath::RadiansToDegrees(FMath::Atan2(R.M[1][2], R.M[2][2]))
                                    : FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-R.M[0][2], -1.0, 1.0)));
}

FVector FFFXFaceRig::Carry(EFFXFaceRole Role, const FVector& Anchor, const FMatrix& PosedInFaceRoot) const
{
    const FVector AtRest = Anchor * EyeSpacing;
    const FVector InJoint = JointFromFaceByRole[static_cast<int32>(Role)].TransformPosition(AtRest);
    return (PosedInFaceRoot.TransformPosition(InJoint) * FaceRootScale - AtRest) / EyeSpacing;
}

TArray<EFFXFaceRole> FFFXFaceRig::MissingRoles() const
{
    TArray<EFFXFaceRole> Missing;
    for (int32 Role = 0; Role < RoleCount; ++Role)
    {
        if (JointByRole[Role] == INDEX_NONE) Missing.Add(static_cast<EFFXFaceRole>(Role));
    }
    return Missing;
}
