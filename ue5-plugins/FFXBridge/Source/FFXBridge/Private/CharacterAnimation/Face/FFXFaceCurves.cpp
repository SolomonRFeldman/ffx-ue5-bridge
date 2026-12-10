#include "CharacterAnimation/Face/FFXFaceCurves.h"

#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Face/FFXFaceSolver.h"
#include "CharacterAnimation/Face/FFXMetaHumanFace.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "CharacterAnimation/Skeleton/FFXSkeletonFile.h"
#include "Misc/Paths.h"

namespace
{
    // Bot: An eyeball's turn that takes its look curve full: down or up, and to either side.
    constexpr double LookUpDownAt = 25.0;
    constexpr double LookSideAt = 30.0;

    struct FLookCurves
    {
        EFFXFaceRole Eye;
        FName Down, Up, Left, Right;
    };

    FLookCurves LookCurvesOf(EFFXFaceRole Eye, const TCHAR* Side)
    {
        const auto Curve = [Side](const TCHAR* Look) { return FFFXMetaHumanFace::ExpressionCurve(*(FString(Look) + Side)); };
        return { Eye, Curve(TEXT("eyeLookDown")), Curve(TEXT("eyeLookUp")), Curve(TEXT("eyeLookLeft")), Curve(TEXT("eyeLookRight")) };
    }

    const FLookCurves Looks[] = { LookCurvesOf(EFFXFaceRole::EyeL, TEXT("L")), LookCurvesOf(EFFXFaceRole::EyeR, TEXT("R")) };
}

void FFFXFaceCurves::Convert(const FFFXModelSkeleton& Model, TConstArrayView<FTransform> Pose, const FFFXFaceSolver& Solver,
                             TArray<TPair<FName, float>>& OutCurves)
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
    if (!Rig.IsFound()) return HoldStill(Model.ModelId, TEXT("has no face rig"));
    if (!AllPosed()) return HoldStill(Model.ModelId, TEXT("has face joints its pose doesn't cover"));
    const FFFXFaceRest* Held = RestOf(Model.ModelId);
    if (!Held) return HoldStill(Model.ModelId, TEXT("has no measured face in MetaHumanFaceRest"));

    const auto TurnOf = [&](EFFXFaceRole Role, EFFXFaceTurn Axis)
    {
        const int32 Joint = Rig.JointOf(Role);
        return Rig.Turn(Role, Axis, FFXModelBasis::ToFfx(Pose[Joint].GetRelativeTransform(Pose[Joints[Joint].ParentIndex])));
    };
    const auto SpotMove = [&](EFFXFaceRole Role)
    {
        FVector Moved = FVector::ZeroVector;
        const FFFXFaceSpot* Spot = Held->Spots.FindByPredicate([Role](const FFFXFaceSpot& Each) { return Each.Role == Role; });
        if (!Spot) return Moved;
        for (const FFFXFaceCarrier& Carrier : Spot->Carriers)
        {
            const int32 Joint = Rig.JointOf(Carrier.Joint);
            if (Joint == INDEX_NONE) continue;
            const FMatrix Posed = FFXModelBasis::ToFfx(Pose[Joint].GetRelativeTransform(Pose[Rig.GetFaceRoot()]));
            Moved += Carrier.Weight * Rig.Carry(Carrier.Joint, Carrier.Anchor, Posed);
        }
        return Moved;
    };
    const auto HeldOffset = [Held](EFFXFaceRole Role)
    {
        FVector Offset = FVector::ZeroVector;
        for (const FFFXFaceOffset& Each : Held->Offsets)
        {
            if (Each.Role == Role) Offset += Each.Value;
        }
        return Offset;
    };

    const TArray<EFFXFaceRole>& Roles = Solver.GetRoles();
    Targets.Init(FVector::ZeroVector, Roles.Num());
    for (int32 Point = 0; Point < Roles.Num(); ++Point)
    {
        const EFFXFaceRole Role = Roles[Point];
        const bool bLid = Role == EFFXFaceRole::UpperLidL || Role == EFFXFaceRole::UpperLidR;
        const EFFXFaceRole Eye = Role == EFFXFaceRole::UpperLidL ? EFFXFaceRole::EyeL : EFFXFaceRole::EyeR;
        if (Rig.JointOf(Role) == INDEX_NONE || (bLid && Rig.JointOf(Eye) == INDEX_NONE)) continue;
        if (bLid)
        {
            // Bot: FFX's lids follow the gaze, as a MetaHuman's look curves already do, so only the lid's own closing counts.
            const double Shut = FMath::Clamp((TurnOf(Role, EFFXFaceTurn::Rx) - TurnOf(Eye, EFFXFaceTurn::Rx)) / Held->LidShutAt, -1.0, 1.0);
            // Bot: Squared, as a lid FFX holds a little low reads as a squint on a MetaHuman; a shut one still shuts.
            Targets[Point] = Solver.GetBlinkMove(Point) * (Shut > 0.0 ? Shut * Shut : Shut);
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
    for (const TPair<FName, float>& Curve : Held->Expression) Sums.FindOrAdd(Curve.Key) += Curve.Value;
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

void FFFXFaceCurves::OpenJaw(float Open, TArray<TPair<FName, float>>& InOutCurves)
{
    static const FName JawOpen = FFFXMetaHumanFace::ExpressionCurve(TEXT("jawOpen"));
    TPair<FName, float>* Curve = InOutCurves.FindByPredicate([](const TPair<FName, float>& Each) { return Each.Key == JawOpen; });
    if (!Curve) Curve = &InOutCurves.Emplace_GetRef(JawOpen, 0.0f);
    Curve->Value = FMath::Max(Curve->Value, Open);
}

void FFFXFaceCurves::ShutEyes(float Shut, TArray<TPair<FName, float>>& InOutCurves)
{
    static const FName BlinkL = FFFXMetaHumanFace::ExpressionCurve(TEXT("eyeBlinkL"));
    static const FName BlinkR = FFFXMetaHumanFace::ExpressionCurve(TEXT("eyeBlinkR"));
    InOutCurves.Emplace(BlinkL, Shut);
    InOutCurves.Emplace(BlinkR, Shut);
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

const FFFXFaceRest* FFFXFaceCurves::RestOf(uint16 ModelId)
{
    if (const FFFXFaceRest* const* Known = RestByModel.Find(ModelId)) return *Known;

    FString Path;
    const FName Name = FFXModelPath::ToPath(ModelId, Path) ? FName(FPaths::GetCleanFilename(Path)) : NAME_None;
    const FFFXFaceRest* Rest = MetaHumanFaceRest().FindByPredicate([Name](const FFFXFaceRest& Each) { return Each.Model == Name; });
    return RestByModel.Add(ModelId, Rest);
}

void FFFXFaceCurves::HoldStill(uint16 ModelId, const TCHAR* Why)
{
    if (HeldStill.Contains(ModelId)) return;
    HeldStill.Add(ModelId);
    UE_LOG(LogTemp, Error, TEXT("[ffx-face] %s %s; its face holds still"), *FFXModelPath::Describe(ModelId), Why);
}
