#include "Pause/FFXPauseKey.h"

#include "Pause/FFXPauseSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"

bool FFXPauseKey::OwnsStart(const UFFXPauseSubsystem& Pause)
{
    return Pause.IsPaused() || Pause.IsFfxInPlay();
}

void FFXPauseKey::Update(const APlayerController& PlayerController, UFFXPauseSubsystem& Pause)
{
    const UPlayerInput* Input = PlayerController.PlayerInput;
    if (!Input) return;

    // Bot: Tracked while Start is FFX's too, so a Start held from the title into play doesn't pause on arrival.
    const bool bDown = Input->GetRawKeyValue(EKeys::Gamepad_Special_Right) != 0.0f || Input->GetRawKeyValue(EKeys::Z) != 0.0f;
    if (bDown && !bWasDown && OwnsStart(Pause)) Pause.TogglePaused();
    bWasDown = bDown;
}
