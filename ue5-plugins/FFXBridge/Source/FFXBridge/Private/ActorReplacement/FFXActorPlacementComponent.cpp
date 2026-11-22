#include "ActorReplacement/FFXActorPlacementComponent.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorPlacementComponent)

void UFFXActorPlacementComponent::BeginPlay()
{
    Super::BeginPlay();

    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    FfxActor = Hub ? Hub->GetBoundActor(GetOwner()) : FFFXActorHandle();
    if (!FfxActor.IsSet()) return;

    FrameReadHandle = Hub->OnFrameRead.AddUObject(this, &UFFXActorPlacementComponent::Place);
}

void UFFXActorPlacementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>()) Hub->OnFrameRead.Remove(FrameReadHandle);
    Super::EndPlay(EndPlayReason);
}

void UFFXActorPlacementComponent::Place()
{
    FFFXActorPlacementState Placement;
    if (GetWorld()->GetSubsystem<UFFXActorHub>()->TryGetPlacement(FfxActor, Placement)) Apply(Placement);
}

void UFFXActorPlacementComponent::Apply(const FFFXActorPlacementState& Placement)
{
    AActor* Owner = GetOwner();
    Owner->SetActorTransform(Placement.Transform, false, nullptr, ETeleportType::TeleportPhysics);

    if (!LastDrawn.IsSet() || LastDrawn.GetValue() != Placement.bDrawn)
    {
        LastDrawn = Placement.bDrawn;
        Owner->SetActorHiddenInGame(!Placement.bDrawn);
    }
}
