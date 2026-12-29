#include "ActorReplacement/FFXHandsOnItem.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"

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
    const UFFXActorSubsystem* Actors = World ? World->GetSubsystem<UFFXActorSubsystem>() : nullptr;
    const UFFXActor* Holder = Actors ? Actors->GetActorOf(Mesh.GetOwner()) : nullptr;
    if (!Holder) return NullOpt;

    for (const UFFXActor* Item : Holder->GetHeldActors())
    {
        if (!Item->IsVisible() || !Item->IsHeldAt(EFFXModelPoint::RightHand)) continue;
        if (!Item->IsReplacedByMod()) return Item->GetTransform().GetLocation();
    }
    return NullOpt;
}
