#include "PlaySession/FFXPlaySessionCommands.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FFXBridgeSettings.h"

bool UFFXPlaySessionCommands::ShouldCreateSubsystem(UObject* Outer) const
{
    const UWorld* World = Cast<UWorld>(Outer);
    return World && World->WorldType == EWorldType::PIE && Super::ShouldCreateSubsystem(Outer);
}

void UFFXPlaySessionCommands::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    const TArray<FString>& Commands = GetDefault<UFFXBridgeSettings>()->PlaySessionConsoleCommands;
    if (Commands.IsEmpty())
    {
        return;
    }
    UGameViewportClient* Viewport = InWorld.GetGameViewport();
    if (!Viewport)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: [play-session] %s has no game viewport for its console commands"), *InWorld.GetName());
        return;
    }
    for (const FString& Command : Commands)
    {
        Viewport->ConsoleCommand(Command);
    }
}
