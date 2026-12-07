#include "Weather/FFXWindComponent.h"

#include "Components/WindDirectionalSourceComponent.h"
#include "Weather/FFXWeatherHub.h"

UFFXWindComponent::UFFXWindComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UFFXWindComponent::BeginPlay()
{
    Super::BeginPlay();

    Source = GetOwner()->FindComponentByClass<UWindDirectionalSourceComponent>();
    if (!Source)
    {
        UE_LOG(LogTemp, Warning, TEXT("FFX Wind on %s has no Wind Directional Source to drive"), *GetOwner()->GetActorNameOrLabel());
        SetComponentTickEnabled(false);
        return;
    }
    Source->SetMobility(EComponentMobility::Movable);
}

void UFFXWindComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    const FFFXWindState Wind = GetWorld()->GetSubsystem<UFFXWeatherHub>()->GetWind();
    Source->SetWorldRotation(Wind.Direction.Rotation());
    Source->SetSpeed(Wind.MetresPerSecond);
}
