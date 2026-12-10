#include "CharacterAnimation/Face/FFXFaceCurves.h"

#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Face/FFXFaceSolver.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Misc/Paths.h"

namespace
{
    // Bot: FFXModelBasis::ToUnreal undone: the axis map conjugated back out, translation back to FFX units.
    FMatrix FfxBasisLocal(const FTransform& UnrealLocal)
    {
        const FMatrix Unreal = UnrealLocal.ToMatrixWithScale();
        FMatrix Ffx = FMatrix::Identity;
        for (int32 Row = 0; Row < 3; ++Row)
        {
            for (int32 Column = 0; Column < 3; ++Column)
            {
                Ffx.M[FFXModelBasis::AxisSource[Row]][FFXModelBasis::AxisSource[Column]] =
                    FFXModelBasis::AxisSign[Row] * FFXModelBasis::AxisSign[Column] * Unreal.M[Row][Column];
            }
            Ffx.M[3][FFXModelBasis::AxisSource[Row]] = FFXModelBasis::AxisSign[Row] * Unreal.M[3][Row] / FFXModelBasis::UnitsToCentimetres;
        }
        return Ffx;
    }

    // Bot: An eyeball's turn that takes its look curve full: down or up, and to either side.
    constexpr double LookUpDownAt = 25.0;
    constexpr double LookSideAt = 30.0;

    struct FLookCurves
    {
        EFFXFaceRole Eye;
        FName Down, Up, Left, Right;
    };
    const FLookCurves Looks[] = {
        { EFFXFaceRole::EyeL, TEXT("CTRL_expressions_eyeLookDownL"), TEXT("CTRL_expressions_eyeLookUpL"),
          TEXT("CTRL_expressions_eyeLookLeftL"), TEXT("CTRL_expressions_eyeLookRightL") },
        { EFFXFaceRole::EyeR, TEXT("CTRL_expressions_eyeLookDownR"), TEXT("CTRL_expressions_eyeLookUpR"),
          TEXT("CTRL_expressions_eyeLookLeftR"), TEXT("CTRL_expressions_eyeLookRightR") },
    };

    FName ModelName(uint16 ModelId)
    {
        FString Path;
        return FFXModelPath::ToPath(ModelId, Path) ? FName(FPaths::GetCleanFilename(Path)) : NAME_None;
    }
}

void FFFXFaceCurves::Convert(const FFFXModelSkeleton& Model, TConstArrayView<FTransform> Pose, const FFFXFaceSolver& Solver,
                             TConstArrayView<FFFXFaceRest> Rest, TArray<TPair<FName, float>>& OutCurves)
{
    OutCurves.Reset();

    const FFFXFaceRig& Rig = RigOf(Model);
    const TArray<FFFXSkeletonJoint>& Joints = Model.Joints;
    const auto IsPosed = [&](int32 Joint)
    {
        return Joint == INDEX_NONE || (Pose.IsValidIndex(Joint) && Pose.IsValidIndex(Joints[Joint].ParentIndex));
    };
    const auto AllPosed = [&]()
    {
        for (int32 Role = 0; Role < static_cast<int32>(EFFXFaceRole::Count); ++Role)
        {
            if (!IsPosed(Rig.JointOf(static_cast<EFFXFaceRole>(Role)))) return false;
        }
        return IsPosed(Rig.GetFaceRoot());
    };
    if (!Rig.IsFound() || !AllPosed())
    {
        if (!ReportedModels.Contains(Model.ModelId))
        {
            ReportedModels.Add(Model.ModelId);
            UE_LOG(LogTemp, Error, TEXT("[ffx-face] %s %s; its face holds still"), *FFXModelPath::Describe(Model.ModelId),
                   Rig.IsFound() ? TEXT("has face joints its pose doesn't cover") : TEXT("has no face rig"));
        }
        return;
    }

    const auto TurnOf = [&](EFFXFaceRole Role, EFFXFaceTurn Axis)
    {
        const int32 Joint = Rig.JointOf(Role);
        return Rig.Turn(Role, Axis, FfxBasisLocal(Pose[Joint].GetRelativeTransform(Pose[Joints[Joint].ParentIndex])));
    };

    const FName Name = ModelName(Model.ModelId);
    const FFFXFaceRest* ModelRest = Rest.FindByPredicate([Name](const FFFXFaceRest& Each) { return Each.Model == Name; });
    if (!ModelRest)
    {
        if (!ReportedModels.Contains(Model.ModelId))
        {
            ReportedModels.Add(Model.ModelId);
            UE_LOG(LogTemp, Error, TEXT("[ffx-face] %s has no measured face in the node's Rest; its face holds still"),
                   *FFXModelPath::Describe(Model.ModelId));
        }
        return;
    }
    const FFFXFaceRest& Held = *ModelRest;
    const auto SpotMove = [&](EFFXFaceRole Role)
    {
        FVector Moved = FVector::ZeroVector;
        const FFFXFaceSpot* Spot = Held.Spots.FindByPredicate([Role](const FFFXFaceSpot& Each) { return Each.Role == Role; });
        if (!Spot) return Moved;
        for (const FFFXFaceCarrier& Carrier : Spot->Carriers)
        {
            const int32 Joint = Rig.JointOf(Carrier.Joint);
            if (Joint == INDEX_NONE) continue;
            const FMatrix Posed = FfxBasisLocal(Pose[Joint].GetRelativeTransform(Pose[Rig.GetFaceRoot()]));
            Moved += Carrier.Weight * Rig.Carry(Carrier.Joint, Carrier.Anchor, Posed);
        }
        return Moved;
    };
    const auto HeldOffset = [&Held](EFFXFaceRole Role)
    {
        FVector Offset = FVector::ZeroVector;
        for (const FFFXFaceOffset& Each : Held.Offsets)
        {
            if (Each.Role == Role) Offset += Each.Value;
        }
        return Offset;
    };

    const TArray<EFFXFaceRole>& Roles = Solver.GetRoles();
    Targets.SetNumZeroed(Roles.Num());
    for (int32 Point = 0; Point < Roles.Num(); ++Point)
    {
        const EFFXFaceRole Role = Roles[Point];
        const bool bLid = Role == EFFXFaceRole::UpperLidL || Role == EFFXFaceRole::UpperLidR;
        const EFFXFaceRole Eye = Role == EFFXFaceRole::UpperLidL ? EFFXFaceRole::EyeL : EFFXFaceRole::EyeR;
        if (Rig.JointOf(Role) == INDEX_NONE || (bLid && Rig.JointOf(Eye) == INDEX_NONE))
        {
            Targets[Point] = FVector::ZeroVector;
        }
        else if (bLid)
        {
            // Bot: FFX's lids follow the gaze, as a MetaHuman's look curves already do, so only the lid's own closing counts.
            const double Shut = (TurnOf(Role, EFFXFaceTurn::Rx) - TurnOf(Eye, EFFXFaceTurn::Rx)) / Held.LidShutAt;
            Targets[Point] = Solver.GetBlinkMove(Point) * FMath::Clamp(Shut, -1.0, 1.0);
        }
        else
        {
            Targets[Point] = SpotMove(Role) + HeldOffset(Role);
        }
    }

    Sums.Reset();
    Solved.Reset();
    Solver.Solve(Targets, Solved);
    for (const TPair<FName, float>& Curve : Solved) Sums.FindOrAdd(Curve.Key) += Curve.Value;
    for (const TPair<FName, float>& Curve : Held.Expression) Sums.FindOrAdd(Curve.Key) += Curve.Value;
    for (const FLookCurves& Look : Looks)
    {
        if (Rig.JointOf(Look.Eye) == INDEX_NONE) continue;
        const double Down = TurnOf(Look.Eye, EFFXFaceTurn::Rx) / LookUpDownAt, Right = TurnOf(Look.Eye, EFFXFaceTurn::Ry) / LookSideAt;
        Sums.FindOrAdd(Look.Down) += static_cast<float>(Down);
        Sums.FindOrAdd(Look.Up) += static_cast<float>(-Down);
        Sums.FindOrAdd(Look.Right) += static_cast<float>(Right);
        Sums.FindOrAdd(Look.Left) += static_cast<float>(-Right);
    }

    for (const TPair<FName, float>& Sum : Sums) OutCurves.Emplace(Sum.Key, FMath::Clamp(Sum.Value, 0.0f, 1.0f));
}

const FFFXFaceRig& FFFXFaceCurves::RigOf(const FFFXModelSkeleton& Model)
{
    if (const FFFXFaceRig* Known = RigByModel.Find(Model.ModelId)) return *Known;

    const FFFXFaceRig& Rig = RigByModel.Add(Model.ModelId, FFFXFaceRig::Find(Model));
    const TArray<EFFXFaceRole> Missing = Rig.MissingRoles();
    if (Rig.IsFound() && !Missing.IsEmpty())
    {
        const FString Roles = FString::JoinBy(Missing, TEXT(", "), [](EFFXFaceRole Role) { return UEnum::GetDisplayValueAsText(Role).ToString(); });
        UE_LOG(LogTemp, Log, TEXT("[ffx-face] %s's face has no %s; they hold still"), *FFXModelPath::Describe(Model.ModelId), *Roles);
    }
    return Rig;
}
