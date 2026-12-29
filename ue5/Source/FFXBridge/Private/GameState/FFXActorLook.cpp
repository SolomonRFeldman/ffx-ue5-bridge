#include "GameState/FFXActorLook.h"

#include "GameState/FFXActor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorLook)

namespace
{
    // Bot: FFX counts hue, saturation and value in 256ths.
    constexpr double HsvUnits = 256.0;
}

FLinearColor UFFXActorLook::GetTint() const { return GetOuterUFFXActor()->GetLookRecord().Colour; }
FLinearColor UFFXActorLook::GetSweepStartColour() const { return GetOuterUFFXActor()->GetLookRecord().VertexColourOrigin; }
FLinearColor UFFXActorLook::GetSweepEndColour() const { return GetOuterUFFXActor()->GetLookRecord().VertexColourModify; }
float UFFXActorLook::GetSweepStartHeight() const { return GetOuterUFFXActor()->GetLookRecord().VertexColourHeightNow; }

float UFFXActorLook::GetSweepEndHeight() const
{
    const FFFXActorLookRecord Look = GetOuterUFFXActor()->GetLookRecord();
    return Look.VertexColourHeightNow + Look.VertexColourHeightGradient;
}

FVector UFFXActorLook::GetHsvShift() const
{
    const FVector4 HsvScale = GetOuterUFFXActor()->GetLookRecord().HsvScale;
    const bool bShifts = HsvScale.W >= 0.0;
    return bShifts ? FVector(HsvScale) / HsvUnits : FVector::ZeroVector;
}
