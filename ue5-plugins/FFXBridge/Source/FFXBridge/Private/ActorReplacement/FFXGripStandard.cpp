#include "ActorReplacement/FFXGripStandard.h"

#include "ActorReplacement/FFXPalmFit.h"

namespace
{
    FVector NearestAxis(const FVector& Direction, const FVector& Excluded)
    {
        FVector Best = FVector::ZeroVector;
        for (const FVector& Axis : { FVector::XAxisVector, FVector::YAxisVector, FVector::ZAxisVector })
        {
            if (FMath::Abs(Axis | Excluded) > 0.5) continue;
            const FVector Signed = (Axis | Direction) < 0.0 ? -Axis : Axis;
            if ((Signed | Direction) > (Best | Direction)) Best = Signed;
        }
        return Best;
    }
}

const FTransform FFXGripStandard::GripInPalm(FRotator(4.126, -171.842, -89.996), FVector(0.9058, -0.6246, -0.4263));

FTransform FFXGripStandard::OnFfxWeapon(const FFFXPalm& FfxPalm)
{
    const FQuat Held = FfxPalm.Facing() * GripInPalm.GetRotation();
    const FVector X = NearestAxis(Held.GetAxisX(), FVector::ZeroVector);
    const FVector Y = NearestAxis(Held.GetAxisY(), X);
    const FQuat Standard = FMatrix(X, Y, X ^ Y, FVector::ZeroVector).ToQuat();

    // Bot: Where FFX's palm puts the grip on the weapon, turned with the snap about the grip, so the weapon's origin (FFX's
    // anchor) keeps its place in the hand however far the snap turns it.
    const FVector HeldLocation = FfxPalm.Wrist + FfxPalm.Facing().RotateVector(GripInPalm.GetLocation() * FfxPalm.Length());
    return FTransform(Standard, Standard.RotateVector(Held.UnrotateVector(HeldLocation)));
}
