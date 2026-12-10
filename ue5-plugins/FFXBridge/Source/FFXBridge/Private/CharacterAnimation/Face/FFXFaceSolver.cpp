#include "CharacterAnimation/Face/FFXFaceSolver.h"

#include "CharacterAnimation/Face/FFXMetaHumanFace.h"

namespace
{
    // Bot: MetaHuman bones the face's axes come from: the eyes for left, the chin below them for down.
    const FName EyeLBone(TEXT("FACIAL_L_Eye"));
    const FName EyeRBone(TEXT("FACIAL_R_Eye"));
    const FName ChinBone(TEXT("FACIAL_C_Chin2"));
    const FName BlinkL(TEXT("CTRL_expressions_eyeBlinkL"));
    const FName BlinkR(TEXT("CTRL_expressions_eyeBlinkR"));
    constexpr int32 Sweeps = 60;
    // Bot: What each curve costs the mix: more uses fewer curves, each less far.
    constexpr double Penalty = 0.001;

    // Bot: The MetaHuman bone at the spot each FFX role moves: chin, lower lip middle, lip corners, the middles of the lid
    // rims, the brows' inner ends and middles.
    const TPair<EFFXFaceRole, const TCHAR*> PointBones[] = {
        { EFFXFaceRole::Jaw, TEXT("FACIAL_C_Chin2") }, { EFFXFaceRole::LowerLip, TEXT("FACIAL_C_LipLower") },
        { EFFXFaceRole::CornerL, TEXT("FACIAL_L_LipCorner") }, { EFFXFaceRole::CornerR, TEXT("FACIAL_R_LipCorner") },
        { EFFXFaceRole::LowerLidL, TEXT("FACIAL_L_EyelidLowerA2") }, { EFFXFaceRole::LowerLidR, TEXT("FACIAL_R_EyelidLowerA2") },
        { EFFXFaceRole::UpperLidL, TEXT("FACIAL_L_EyelidUpperA2") }, { EFFXFaceRole::UpperLidR, TEXT("FACIAL_R_EyelidUpperA2") },
        { EFFXFaceRole::BrowInnerL, TEXT("FACIAL_L_ForeheadInA3") }, { EFFXFaceRole::BrowInnerR, TEXT("FACIAL_R_ForeheadInA3") },
        { EFFXFaceRole::BrowOuterL, TEXT("FACIAL_L_ForeheadMid2") }, { EFFXFaceRole::BrowOuterR, TEXT("FACIAL_R_ForeheadMid2") },
    };

    TArray<FName> MixedCurves()
    {
        TArray<FName> Made;
        for (const TCHAR* Centre : { TEXT("jawOpen"), TEXT("jawFwd"), TEXT("jawBack") })
        {
            Made.Add(FName(FString(TEXT("CTRL_expressions_")) + Centre));
        }
        for (const TCHAR* Sided : { TEXT("mouthCornerPull"), TEXT("mouthCornerDepress"), TEXT("mouthCornerNarrow"), TEXT("mouthCornerWide"),
                                    TEXT("mouthStretch"), TEXT("mouthLipsPurseU"), TEXT("mouthLipsPurseD"), TEXT("mouthFunnelU"),
                                    TEXT("mouthFunnelD"), TEXT("mouthLowerLipDepress"), TEXT("mouthLowerLipRollIn"), TEXT("mouthSharpCornerPull"),
                                    TEXT("mouthDimple"), TEXT("mouthCornerSharpenU"), TEXT("mouthCornerSharpenD"), TEXT("eyeBlink"),
                                    TEXT("eyeWiden"), TEXT("eyeSquintInner"), TEXT("eyeCheekRaise"), TEXT("eyeLowerLidUp"),
                                    TEXT("eyeLowerLidDown"), TEXT("browDown"), TEXT("browLateral"), TEXT("browRaiseIn"), TEXT("browRaiseOuter") })
        {
            Made.Add(FName(FString(TEXT("CTRL_expressions_")) + Sided + TEXT("L")));
            Made.Add(FName(FString(TEXT("CTRL_expressions_")) + Sided + TEXT("R")));
        }
        return Made;
    }
}

TSharedPtr<const FFFXFaceSolver> FFFXFaceSolver::Measure(const FFFXMetaHumanFace& Face, FString& Error)
{
    const TArray<FName> Curves = MixedCurves();
    TArray<int32> Bones;
    for (const TPair<EFFXFaceRole, const TCHAR*>& Point : PointBones)
    {
        Bones.Add(Face.FindBone(FName(Point.Value)));
        if (Bones.Last() == INDEX_NONE) Error = FString::Printf(TEXT("the face has no bone %s"), Point.Value);
    }
    const int32 EyeL = Face.FindBone(EyeLBone), EyeR = Face.FindBone(EyeRBone), Chin = Face.FindBone(ChinBone);
    if (EyeL == INDEX_NONE || EyeR == INDEX_NONE || Chin == INDEX_NONE) Error = TEXT("the face lacks the eyes or chin its axes come from");
    TArray<FName> Needed(Curves);
    Needed.Append({ BlinkL, BlinkR });
    for (const FName Curve : Needed)
    {
        if (!Face.GetCurves().Contains(Curve)) Error = FString::Printf(TEXT("the face's rig has no curve %s"), *Curve.ToString());
    }
    if (!Error.IsEmpty()) return nullptr;

    TArray<FTransform> Neutral, Posed;
    Face.Pose({}, Neutral);
    const FVector EyeMiddle = (Neutral[EyeL].GetLocation() + Neutral[EyeR].GetLocation()) / 2.0;
    const double EyeSpacing = FVector::Dist(Neutral[EyeL].GetLocation(), Neutral[EyeR].GetLocation());
    const FVector Left = (Neutral[EyeL].GetLocation() - Neutral[EyeR].GetLocation()).GetSafeNormal();
    const FVector Down = FVector::VectorPlaneProject(Neutral[Chin].GetLocation() - EyeMiddle, Left).GetSafeNormal();

    // Bot: Moves are matched across the face only. FFX's depth comes from spots placed by one model's skin, and
    // matching it made Rosa push her jaw and lips forward where FFX's face doesn't.
    const auto MovesOf = [&](FName Curve)
    {
        const TPair<FName, float> One(Curve, 1.0f);
        Face.Pose(MakeArrayView(&One, 1), Posed);
        TArray<FVector> Moved;
        for (const int32 Bone : Bones)
        {
            const FVector Delta = (Posed[Bone].GetLocation() - Neutral[Bone].GetLocation()) / EyeSpacing;
            Moved.Emplace(FVector::DotProduct(Delta, Left), FVector::DotProduct(Delta, Down), 0.0);
        }
        return Moved;
    };

    TSharedPtr<FFFXFaceSolver> Solver = MakeShareable(new FFFXFaceSolver());
    for (const TPair<EFFXFaceRole, const TCHAR*>& Point : PointBones) Solver->Roles.Add(Point.Key);
    Solver->Curves = Curves;
    for (const FName Curve : Curves) Solver->Moves.Append(MovesOf(Curve));

    const TArray<FVector> BlinksL = MovesOf(BlinkL), BlinksR = MovesOf(BlinkR);
    for (int32 Point = 0; Point < Solver->Roles.Num(); ++Point)
    {
        const bool bRight = Solver->Roles[Point] == EFFXFaceRole::UpperLidR;
        Solver->BlinkMove.Add(bRight ? BlinksR[Point] : BlinksL[Point]);
    }

    const int32 CurveCount = Curves.Num(), PointCount = Solver->Roles.Num();
    Solver->Gram.SetNumZeroed(CurveCount * CurveCount);
    for (int32 Curve = 0; Curve < CurveCount; ++Curve)
    {
        for (int32 Other = 0; Other < CurveCount; ++Other)
        {
            double Sum = 0.0;
            for (int32 Point = 0; Point < PointCount; ++Point)
            {
                Sum += FVector::DotProduct(Solver->Moves[Curve * PointCount + Point], Solver->Moves[Other * PointCount + Point]);
            }
            Solver->Gram[Curve * CurveCount + Other] = Sum + (Curve == Other ? Penalty : 0.0);
        }
    }
    return Solver;
}

void FFFXFaceSolver::Solve(TConstArrayView<FVector> Targets, TArray<TPair<FName, float>>& OutCurves) const
{
    const int32 CurveCount = Curves.Num(), PointCount = Roles.Num();
    TArray<double, TInlineAllocator<64>> Toward, Weight;
    Toward.SetNumZeroed(CurveCount);
    Weight.SetNumZeroed(CurveCount);
    for (int32 Curve = 0; Curve < CurveCount; ++Curve)
    {
        for (int32 Point = 0; Point < PointCount; ++Point) Toward[Curve] += FVector::DotProduct(Moves[Curve * PointCount + Point], Targets[Point]);
    }

    // Bot: Coordinate descent on the penalised normal equations, each curve held to 0..1.
    for (int32 Sweep = 0; Sweep < Sweeps; ++Sweep)
    {
        for (int32 Curve = 0; Curve < CurveCount; ++Curve)
        {
            const double* Row = &Gram[Curve * CurveCount];
            double Rest = Toward[Curve];
            for (int32 Other = 0; Other < CurveCount; ++Other)
            {
                if (Other != Curve) Rest -= Row[Other] * Weight[Other];
            }
            Weight[Curve] = Row[Curve] > 0.0 ? FMath::Clamp(Rest / Row[Curve], 0.0, 1.0) : 0.0;
        }
    }

    for (int32 Curve = 0; Curve < CurveCount; ++Curve)
    {
        if (Weight[Curve] > 0.0) OutCurves.Emplace(Curves[Curve], static_cast<float>(Weight[Curve]));
    }
}
