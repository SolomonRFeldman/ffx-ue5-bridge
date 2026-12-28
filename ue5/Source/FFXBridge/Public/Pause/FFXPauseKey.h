#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXHudLayout.h"

class APlayerController;
class UFFXSessionSubsystem;

// Bot: The pause action's keys are UE5's pause while a game is in play, through the HUD layout shown for that time, and
// FFX doesn't get them. Before a game starts Start stays FFX's, since it alone opens the title menu.
class FFXBRIDGE_API FFXPauseKey
{
public:
    static bool OwnsStart(const UFFXSessionSubsystem& Session);

    // Bot: The keys PlayerController's pause action is mapped to, while UE5 owns them; none otherwise.
    static TArray<FKey> OwnedKeys(const APlayerController& PlayerController, const UFFXSessionSubsystem& Session);

    void Follow(APlayerController& PlayerController, const UFFXSessionSubsystem& Session);

private:
    TWeakObjectPtr<UFFXHudLayout> HudLayout;
};
