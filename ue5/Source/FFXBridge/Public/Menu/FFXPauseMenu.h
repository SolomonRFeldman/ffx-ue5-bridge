#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXOptionsMenu.h"
#include "FFXPauseMenu.generated.h"

class UCommonActivatableWidget;
class UCommonActivatableWidgetStack;

// Bot: The framework's plain pause menu, shown when no mod claims the slot: Resume, Settings and Quit down the upper left.
// Settings and Quit's confirmation open over it; Circle there comes back here.
UCLASS()
class FFXBRIDGE_API UFFXPauseMenu : public UFFXOptionsMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;

private:
    void OpenScreen(TSubclassOf<UCommonActivatableWidget> Screen);
    void HandleScreenChanged(UCommonActivatableWidget* Screen);

    // Bot: Holds the screens the options open.
    UPROPERTY()
    TObjectPtr<UCommonActivatableWidgetStack> Screens;
};
