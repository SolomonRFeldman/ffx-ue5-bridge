#include "ActorReplacement/FFXPointSockets.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"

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
    return Names[static_cast<int32>(Point)];
}

USceneComponent* FFXPointSockets::FindOwnerOf(TConstArrayView<AActor*> Actors, FName Socket)
{
    for (AActor* Actor : Actors)
    {
        TInlineComponentArray<USceneComponent*> Components(Actor);
        for (USceneComponent* Component : Components)
        {
            if (Component->DoesSocketExist(Socket)) return Component;
        }
    }
    return nullptr;
}

void FFXPointSockets::PlaceAtSockets(TConstArrayView<AActor*> Actors, TArray<FVector>& Points)
{
    if (Actors.IsEmpty()) return;

    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        const FName Socket = ForPoint(static_cast<EFFXModelPoint>(Index));
        if (const USceneComponent* Owner = FindOwnerOf(Actors, Socket)) Points[Index] = Owner->GetSocketLocation(Socket);
    }
}
