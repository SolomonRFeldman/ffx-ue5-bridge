#include "Levels/FFXRoomReplacementComponent.h"

#include "GameFramework/Actor.h"
#include "UObject/UObjectHash.h"

TArray<UFFXRoomReplacementComponent*> UFFXRoomReplacementComponent::On(const AActor& Actor)
{
    TArray<UFFXRoomReplacementComponent*> Components;
    ForEachObjectWithOuter(&Actor, [&Components](UObject* Object)
    {
        UFFXRoomReplacementComponent* Component = Cast<UFFXRoomReplacementComponent>(Object);
        if (IsValid(Component) && !Component->IsTemplate()) Components.Add(Component);
    }, EGetObjectsFlags::None);
    return Components;
}
