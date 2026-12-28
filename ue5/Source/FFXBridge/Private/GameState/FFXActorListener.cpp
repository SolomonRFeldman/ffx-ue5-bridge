#include "GameState/FFXActorListener.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorListener)

void UFFXActorListener::Activate()
{
    UWorld* World = ListenedFor ? ListenedFor->GetWorld() : nullptr;
    if (!World || !World->IsGameWorld())
    {
        UE_LOG(LogTemp, Error, TEXT("[game-state] %s was given no stand-in to listen for."), *GetClass()->GetName());
        SetReadyToDestroy();
        return;
    }

    RegisterWithGameInstance(ListenedFor);
    ListenedFor->OnEndPlay.AddUniqueDynamic(this, &UFFXActorListener::OnStandInGone);
    Listen(*World, *ListenedFor);
}

void UFFXActorListener::Listen(UWorld& World, AActor& Heard)
{
}

void UFFXActorListener::OnStandInGone(AActor* Actor, EEndPlayReason::Type Reason)
{
    ListenedFor = nullptr;
    SetReadyToDestroy();
}
