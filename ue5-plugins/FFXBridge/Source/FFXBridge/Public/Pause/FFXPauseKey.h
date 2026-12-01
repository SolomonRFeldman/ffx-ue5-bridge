#pragma once

#include "CoreMinimal.h"

class APlayerController;
class UFFXPauseSubsystem;

// Bot: FFX's Start button (gamepad Start, keyboard Z) pauses while a game is in play and resumes while paused. Before a
// game starts it stays FFX's, since it alone opens the title menu.
class FFXBRIDGE_API FFXPauseKey
{
public:
    static bool OwnsStart(const UFFXPauseSubsystem& Pause);

    void Update(const APlayerController& PlayerController, UFFXPauseSubsystem& Pause);

private:
    bool bWasDown = false;
};
