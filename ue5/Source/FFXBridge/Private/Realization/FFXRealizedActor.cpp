#include "Realization/FFXRealizedActor.h"

#include "ActorReplacement/FFXActorPlacementComponent.h"
#include "Realization/FFXRealizedHold.h"
#include "Realization/FFXRealizedMeshComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRealizedActor)

AFFXRealizedActor::AFFXRealizedActor()
{
    PrimaryActorTick.bCanEverTick = true;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RealizedMesh = CreateDefaultSubobject<UFFXRealizedMeshComponent>(TEXT("RealizedMesh"));
    RealizedMesh->SetupAttachment(RootComponent);
    RealizedMesh->bHiddenUntilComplete = true;
    Placement = CreateDefaultSubobject<UFFXActorPlacementComponent>(TEXT("Placement"));
}

void AFFXRealizedActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    RealizedMesh->SetRelativeTransform(FFXRealizedHold::ModelOnPoint(*this));
}

bool AFFXRealizedActor::IsShown() const
{
    return RealizedMesh->IsComplete();
}
