#pragma once

#include "CoreMinimal.h"
#include "Input/FFXInputData.h"

class APlayerController;

// Reads an APlayerController's raw controller/keyboard state each tick, translates it into
// FFX's button wire format, and writes it to shared memory via FFXSharedInputWriter. Owns its
// own connection state - UFFXBridgeComponent just owns an instance of this and calls
// Open/Update/Close, the counterpart to the FFX-to-UE5 geometry stream flowing the opposite
// (FFX -> UE5) data direction.
class FFXBRIDGE_API FFXInputForwarder
{
public:
    bool Open();
    void Close();

    // Reads PC's current input and writes it to FFX. No-op if PC is null or the writer isn't
    // connected.
    void Update(APlayerController* PC, bool bReadRawKeys = false);

    bool IsConnected() const { return bIsConnected; }

private:
    FFXSharedInputWriter Writer;
    bool bIsConnected = false;
};
