#include "GameState/FFXActorPoint.h"

#include "GameState/FFXActor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorPoint)

UFFXActor* UFFXActorPoint::GetActor() const { return Actor; }
FVector UFFXActorPoint::GetLocation() const { return Actor ? Actor->GetModelPoint(Point) : Spot; }

bool UFFXActorPoint::TryGetPoint(EFFXModelPoint& OutPoint) const
{
    OutPoint = Point;
    return Actor != nullptr;
}

UFFXActorPoint* UFFXActorPoint::OnActor(UFFXActorPoint* Known, UObject& Outer, UFFXActor& InActor, EFFXModelPoint InPoint)
{
    if (Known && Known->Actor == &InActor && Known->Point == InPoint) return Known;

    UFFXActorPoint* Made = NewObject<UFFXActorPoint>(&Outer);
    Made->Actor = &InActor;
    Made->Point = InPoint;
    return Made;
}

UFFXActorPoint* UFFXActorPoint::AtSpot(UFFXActorPoint* Known, UObject& Outer, const FVector& InSpot)
{
    if (Known && !Known->Actor && Known->Spot == InSpot) return Known;

    UFFXActorPoint* Made = NewObject<UFFXActorPoint>(&Outer);
    Made->Spot = InSpot;
    return Made;
}
