#include "Realization/FFXRealizedActors.h"

#include "Components/SceneComponent.h"
#include "Levels/FFXRoomReplacementComponent.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXRealizedActors)

AFFXRealizedActors::AFFXRealizedActors()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    Replacement = CreateDefaultSubobject<UFFXRoomReplacementComponent>(TEXT("Replacement"));
    Replacement->RoomParts = { EFFXRoomPart::RealizedActors };
}
