#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/Face/FFXFaceRest.h"

class FFFXMetaHumanFace;

// Finds the mix of a MetaHuman face's expression curves, each 0..1, that moves its point bones as an FFX face moves the
// same spots: least squares, with a small penalty on each curve so the solve uses no curve it doesn't need. Each curve's
// movement of each bone is measured once from the face's own rig, along its face's axes (+x its left, +y down, +z
// back), in its eye spacings.
class FFFXFaceSolver
{
public:
    // Bot: Null, with Error set, for a face that lacks a point bone, a curve, or the eyes and chin its axes come from.
    static TSharedPtr<const FFFXFaceSolver> Measure(const FFFXMetaHumanFace& Face, FString& Error);

    // Bot: The face's points, in the order Solve takes their targets.
    const TArray<EFFXFaceRole>& GetRoles() const { return Roles; }

    // Bot: How far a point bone goes when the face blinks, for upper lids, whose targets are a fraction of shut.
    const FVector& GetBlinkMove(int32 Point) const { return BlinkMove[Point]; }

    // Bot: Targets, one per point: how far each should go from the neutral face.
    void Solve(TConstArrayView<FVector> Targets, TArray<TPair<FName, float>>& OutCurves) const;

private:
    TArray<EFFXFaceRole> Roles;
    TArray<FName> Curves;
    TArray<FVector> BlinkMove;
    // Bot: Moves[Curve * Points + Point]; Gram[Curve * Curves + Other], the penalty on its diagonal.
    TArray<FVector> Moves;
    TArray<double> Gram;
};
