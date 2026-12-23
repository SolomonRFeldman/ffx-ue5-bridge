#pragma once

#include "CoreMinimal.h"
#include "FFXSdlController.h"

// Bot: Every controller SDL finds, merged into the one the player holds, so a controller Windows shows twice still
// presses each button once. SDL itself leaves out the virtual pad Steam Input makes, or the real one behind it when Steam
// started the game. The names and the rumble are those of the controller used last.
class FFXSdlControllers
{
public:
    // Bot: Null, with the reason logged, when SDL can't start.
    static TUniquePtr<FFXSdlControllers> Start();
    ~FFXSdlControllers();

    FFXSdlControllers(const FFXSdlControllers&) = delete;
    FFXSdlControllers& operator=(const FFXSdlControllers&) = delete;

    void Poll();

    bool IsAnyConnected() const { return !Controllers.IsEmpty(); }
    const FFXControllerState& GetState() const { return Merged; }
    FName GetModel() const;

    // Bot: 0..1 per motor, held until changed.
    void SetRumble(float Large, float Small);

private:
    explicit FFXSdlControllers(void* InLibrary) : Library(InLibrary) {}

    void CloseDisconnected();
    void OpenConnected();
    void Use(uint32 Id);
    void SendRumble();

    void* Library;
    // Bot: By SDL's joystick id, which a reconnected controller gets anew.
    TMap<uint32, TUniquePtr<FFXSdlController>> Controllers;
    TSet<uint32> Refused;
    FFXControllerState Merged;
    uint32 LastUsed = 0;

    float RumbleLarge = 0.0f;
    float RumbleSmall = 0.0f;
    double RumbleSentSeconds = 0.0;
};
