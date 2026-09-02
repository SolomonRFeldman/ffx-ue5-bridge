#include "Replacement/FFXReplacementMap.h"

#include "Engine/Engine.h"
#include "Replacement/FFXReplacementSubsystem.h"

#if WITH_EDITOR

void UFFXReplacementMap::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->Publish();
}

#endif
