#include "Weather/FFXWindSource.h"

#include "Components/WindDirectionalSourceComponent.h"
#include "Weather/FFXWindComponent.h"

AFFXWindSource::AFFXWindSource()
{
    Source = CreateDefaultSubobject<UWindDirectionalSourceComponent>(TEXT("Source"));
    Source->SetMobility(EComponentMobility::Movable);
    Source->Speed = 0.0f;
    RootComponent = Source;

    Wind = CreateDefaultSubobject<UFFXWindComponent>(TEXT("Wind"));
}
