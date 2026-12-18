#include "ActorReplacement/FFXHandsOnItem.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
    // Bot: A full reach takes a sixth of a second.
    constexpr float BlendRate = 6.0f;
}

const FFFXItemTargets& FFFXHandsOnItem::Update(const USkeletalMeshComponent& Mesh, float DeltaSeconds)
{
    Targets.FfxRightHand = FindFfxRightHand(Mesh);
    if (Targets.FfxRightHand) Targets.FfxRightHand = Mesh.GetComponentTransform().InverseTransformPosition(*Targets.FfxRightHand);
    Targets.HoldAlpha = FMath::FInterpConstantTo(Targets.HoldAlpha, Targets.FfxRightHand ? 1.0f : 0.0f, DeltaSeconds, BlendRate);
    return Targets;
}

TOptional<FVector> FFFXHandsOnItem::FindFfxRightHand(const USkeletalMeshComponent& Mesh)
{
    const UWorld* World = Mesh.GetWorld();
    const UFFXActorHub* Hub = World ? World->GetSubsystem<UFFXActorHub>() : nullptr;
    if (!Hub) return NullOpt;

    for (const FFFXActorHandle& Attached : Hub->GetAttachedActors(Hub->GetBoundActor(Mesh.GetOwner())))
    {
        FFFXActorPlacementState Item;
        if (!Hub->TryGetPlacement(Attached, Item) || !Item.bDrawn || Item.AttachedToPoint != EFFXModelPoint::RightHand) continue;
        if (!Hub->IsModelReplaced(Attached)) return Item.Transform.GetLocation();
    }
    return NullOpt;
}
