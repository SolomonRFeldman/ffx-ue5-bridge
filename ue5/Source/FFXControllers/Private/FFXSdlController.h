#pragma once

#include "CoreMinimal.h"
#include "FFXControllerState.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"

struct SDL_Gamepad;

// Bot: One controller open in SDL, closed with this.
class FFXSdlController
{
public:
    // Bot: UE5's key for each bit of FFXControllerState::Buttons.
    static TConstArrayView<FGamepadKeyNames::Type> ButtonKeys();

    explicit FFXSdlController(SDL_Gamepad& InGamepad);
    ~FFXSdlController();

    FFXSdlController(const FFXSdlController&) = delete;
    FFXSdlController& operator=(const FFXSdlController&) = delete;

    bool IsConnected() const;
    FString Name() const;
    FName Model() const;

    // Bot: True when the player used it since the last read.
    bool Read();
    const FFXControllerState& GetState() const { return State; }

    // Bot: 0..1 for the large, low motor and the small, high one, until DurationMilliseconds pass or the next call.
    void Rumble(float Large, float Small, uint32 DurationMilliseconds);

private:
    SDL_Gamepad& Gamepad;
    FFXControllerState State;
};
