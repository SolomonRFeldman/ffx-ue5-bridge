#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXHudLayout.h"

class APlayerController;
class UFFXPauseSubsystem;

// Bot: FFX's Start button is UE5's pause while a game is in play, through the HUD layout shown for that time. Before a
// game starts it stays FFX's, since it alone opens the title menu.
class FFXBRIDGE_API FFXPauseKey
{
public:
    static bool OwnsStart(const UFFXPauseSubsystem& Pause);

    void Follow(APlayerController& PlayerController, const UFFXPauseSubsystem& Pause);

private:
    TWeakObjectPtr<UFFXHudLayout> HudLayout;
};
