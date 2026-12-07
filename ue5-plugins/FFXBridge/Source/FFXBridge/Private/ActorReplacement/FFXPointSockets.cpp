#include "ActorReplacement/FFXPointSockets.h"

#include "Components/SkinnedMeshComponent.h"
#include "GameFramework/Actor.h"

const FName FFXPointSockets::AttachPoint(TEXT("FFX_AttachPoint"));
const FName FFXPointSockets::OffHandGrip(TEXT("FFX_OffHandGrip"));
const FName FFXPointSockets::TrailStart(TEXT("FFX_TrailStart"));
const FName FFXPointSockets::TrailEnd(TEXT("FFX_TrailEnd"));

FTransform FFFXPointSocket::GetWorldTransform() const
{
    return Parent->GetSocketTransform(Socket);
}

FName FFXPointSockets::ForPoint(EFFXModelPoint Point)
{
    static const TArray<FName> Names = []
    {
        TArray<FName> ByPoint;
        for (int32 Index = 0; Index < FFXModelPoints::Count; ++Index)
        {
            ByPoint.Add(FName(TEXT("FFX_") + StaticEnum<EFFXModelPoint>()->GetNameStringByValue(Index)));
        }
        return ByPoint;
    }();
    return Names[static_cast<int32>(FFXModelPoints::NamedAs(Point))];
}

FName FFXPointSockets::ForWeaponPoint(EFFXModelPoint Point)
{
    if (Point == EFFXModelPoint::WeaponHand) return TrailStart;
    if (Point == EFFXModelPoint::Head) return TrailEnd;
    return NAME_None;
}

bool FFXPointSockets::FindPoint(TConstArrayView<AActor*> Actors, FName Name, FFFXPointSocket& Out)
{
    for (AActor* Actor : Actors)
    {
        TInlineComponentArray<USceneComponent*> Components(Actor);
        for (USceneComponent* Component : Components)
        {
            if (Component->GetFName() == Name)
            {
                Out = { Component, NAME_None };
                return true;
            }
            if (!Component->DoesSocketExist(Name)) continue;

            const USkinnedMeshComponent* Follower = Cast<USkinnedMeshComponent>(Component);
            USkinnedMeshComponent* Leader = Follower ? Follower->LeaderPoseComponent.Get() : nullptr;
            Out = { Leader && Leader->DoesSocketExist(Name) ? Leader : Component, Name };
            return true;
        }
    }
    return false;
}

bool FFXPointSockets::Find(TConstArrayView<AActor*> Actors, EFFXModelPoint Point, FFFXPointSocket& Out)
{
    return FindPoint(Actors, ForPoint(Point), Out);
}

FTransform FFXPointSockets::AttachPointOf(const AActor& Actor, const FVector& ActorScale)
{
    FFFXPointSocket Found;
    if (!FindPoint({ const_cast<AActor*>(&Actor) }, AttachPoint, Found)) return FTransform::Identity;

    const FTransform Unscaled = Found.GetWorldTransform().GetRelativeTransform(Actor.GetActorTransform());
    return FTransform(Unscaled.GetRotation(), Unscaled.GetLocation() * ActorScale);
}

void FFXPointSockets::PlaceAtSockets(TConstArrayView<AActor*> Actors, TArray<FVector>& Points)
{
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        FFFXPointSocket Found;
        if (Find(Actors, static_cast<EFFXModelPoint>(Index), Found)) Points[Index] = Found.GetWorldTransform().GetLocation();
    }
}
