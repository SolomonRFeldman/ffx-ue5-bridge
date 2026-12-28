#include "Menu/FFXMenuSlotSubsystem.h"

#include "CommonGameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameState/FFXSessionSubsystem.h"
#include "Menu/FFXMenu.h"
#include "Menu/FFXMenuClaims.h"

void UFFXMenuSlotSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    Collection.InitializeDependency<UFFXSessionSubsystem>()->OnPauseRequested.AddUObject(this, &UFFXMenuSlotSubsystem::OnPauseRequested);
}

bool UFFXMenuSlotSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXMenuSlotSubsystem::OnPauseRequested(bool bPaused)
{
    if (bPaused) Open();
    else Close();
}

void UFFXMenuSlotSubsystem::Open()
{
    if (Menu)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menu can't open: it is already open."));
        return;
    }
    APlayerController* PlayerController = GetWorld()->GetFirstPlayerController();
    if (!PlayerController || !Cast<UCommonGameViewportClient>(GetWorld()->GetGameViewport()))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menu can't open, so the game resumes: %s"), !PlayerController
            ? TEXT("there is no player controller.")
            : TEXT("CommonUI can't route its input. The project's DefaultEngine.ini needs GameViewportClientClassName=/Script/CommonUI.CommonGameViewportClient under [/Script/Engine.Engine]."));
        // Bot: Only the menu resumes, so a pause it can't show would never end.
        GetWorld()->GetSubsystem<UFFXSessionSubsystem>()->SetPaused(false);
        return;
    }

    Menu = CreateWidget<UFFXMenu>(PlayerController, FFXMenuClaims::Winner());
    if (!Menu)
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: the menu couldn't be created, so the game resumes."));
        GetWorld()->GetSubsystem<UFFXSessionSubsystem>()->SetPaused(false);
        return;
    }
    Menu->AddToViewport(100);
    Menu->ActivateWidget();
}

void UFFXMenuSlotSubsystem::Close()
{
    if (!Menu) return;

    Menu->DeactivateWidget();
    Menu->RemoveFromParent();
    Menu = nullptr;
}
