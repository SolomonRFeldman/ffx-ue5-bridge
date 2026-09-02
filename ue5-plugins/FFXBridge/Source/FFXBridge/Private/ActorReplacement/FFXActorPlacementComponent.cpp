#include "ActorReplacement/FFXActorPlacementComponent.h"

#include "ActorReplacement/FFXActorHub.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorPlacementComponent)

UFFXActorPlacementComponent::UFFXActorPlacementComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UFFXActorPlacementComponent::BeginPlay()
{
    Super::BeginPlay();

    UFFXActorHub* Hub = GetWorld()->GetSubsystem<UFFXActorHub>();
    FfxActor = Hub ? Hub->GetBoundActor(GetOwner()) : FFFXActorHandle();
    if (!FfxActor.IsSet())
    {
        SetComponentTickEnabled(false);
        return;
    }

    Hub->TickAfterBridge(*this);
}

void UFFXActorPlacementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    FFFXActorPlacementState Placement;
    switch (GetWorld()->GetSubsystem<UFFXActorHub>()->GetPlacement(FfxActor, Placement))
    {
    case UFFXActorHub::EPlacementResult::Found:
        if (Placement.FrameId != LastFrameId) Apply(Placement);
        return;
    case UFFXActorHub::EPlacementResult::FrameMissing:
        Fail(TEXT("FFX's placements for the shown frame are missing"));
        return;
    case UFFXActorHub::EPlacementResult::NoFrame:
    case UFFXActorHub::EPlacementResult::ActorGone:
        return;
    }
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

    LastFrameId = Placement.FrameId;
    LastFailure.Reset();
}

void UFFXActorPlacementComponent::Fail(const FString& Reason)
{
    if (Reason == LastFailure) return;
    LastFailure = Reason;
    UE_LOG(LogTemp, Error, TEXT("[actor-placement] %s stays where it is: %s"), *GetNameSafe(GetOwner()), *Reason);
}
