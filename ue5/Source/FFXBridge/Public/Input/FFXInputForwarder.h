#pragma once

#include "CoreMinimal.h"
#include "Input/FFXInputData.h"

class APlayerController;

// Bot: Forwards the player's gamepad and keyboard to FFX as they are, every key FFX has a code for, so FFX's own
// bindings decide what each does. Only the withheld keys (UE5's pause key in play) stay UE5's alone.
// UFFXBridgeComponent owns an instance and calls Open/Update/Close.
class FFXBRIDGE_API FFXInputForwarder
{
public:
    bool Open();
    void Close();

    // Bot: Reads PC's current input and writes it to FFX, leaving out WithheldKeys, or no input when
    // bTakesInput is false. No-op if PC is null or the writer isn't connected.
    void Update(APlayerController* PC, TConstArrayView<FKey> WithheldKeys, bool bTakesInput);

    bool IsConnected() const { return bIsConnected; }

private:
    FFXSharedInputWriter Writer;
    bool bIsConnected = false;
};
