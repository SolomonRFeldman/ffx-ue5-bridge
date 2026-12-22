#include "Realization/FFXRealizedActor.h"

#include "ActorReplacement/FFXActorPlacementComponent.h"
#include "Realization/FFXRealizedMeshComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRealizedActor)

AFFXRealizedActor::AFFXRealizedActor()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    RealizedMesh = CreateDefaultSubobject<UFFXRealizedMeshComponent>(TEXT("RealizedMesh"));
    RealizedMesh->SetupAttachment(RootComponent);
    RealizedMesh->bHiddenUntilComplete = true;
    Placement = CreateDefaultSubobject<UFFXActorPlacementComponent>(TEXT("Placement"));
    Placement->bAttachesToStandIns = false;
}

bool AFFXRealizedActor::IsShown() const
{
    return RealizedMesh->IsComplete();
}
