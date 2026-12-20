#include "Audio/FFXGameAudioSubsystem.h"

#include "Audio/FFXGameAudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

void UFFXGameAudioSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    FActorSpawnParameters Params;
    Params.Name = TEXT("FFXGameAudio");
    Params.ObjectFlags = RF_Transient;
    AActor* Speaker = InWorld.SpawnActor<AActor>(Params);

    GameAudio = NewObject<UFFXGameAudioComponent>(Speaker, TEXT("GameAudio"));
    Speaker->SetRootComponent(GameAudio);
    GameAudio->RegisterComponent();
    GameAudio->Start();
}

bool UFFXGameAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
