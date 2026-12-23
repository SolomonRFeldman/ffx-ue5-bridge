#pragma once

#include "CoreMinimal.h"
#include "FFXControllerState.h"
#include "FFXSdlControllers.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GenericPlatform/GenericInputDeviceMap.h"
#include "GenericPlatform/IInputInterface.h"
#include "IInputDevice.h"

// Bot: Sends the player's controllers to UE5 as one gamepad, with the keys, repeats and thresholds of Epic's XInput device,
// whose place it takes.
class FFXControllerDevice : public IInputDevice
{
public:
    FFXControllerDevice(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler, TUniquePtr<FFXSdlControllers> InControllers);

    virtual void Tick(float DeltaTime) override {}
    virtual void SendControllerEvents() override;
    virtual void SetMessageHandler(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler) override { MessageHandler = InMessageHandler; }
    virtual bool Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar) override { return false; }
    virtual void SetChannelValue(int32 ControllerId, FForceFeedbackChannelType ChannelType, float Value) override;
    virtual void SetChannelValues(int32 ControllerId, const FForceFeedbackValues& Values) override;
    virtual bool IsGamepadAttached() const override { return bConnected; }

private:
    // Bot: A key held by a button, a trigger or a stick's direction.
    struct FHeldKey
    {
        FGamepadKeyNames::Type Key;
        bool bHeld = false;
        double NextRepeatSeconds = 0.0;
    };

    void Describe();
    void Connect();
    void Disconnect();
    void Send(const FFXControllerState& State);
    void SendAxis(const FGamepadKeyNames::Type& Key, EFFXControllerAxis Axis, const FFXControllerState& State, float DeadZone);
    void SendKey(FHeldKey& Key, bool bHeld);

    TSharedRef<FGenericApplicationMessageHandler> MessageHandler;
    TUniquePtr<FFXSdlControllers> Controllers;

    TInputDeviceMap<int32> DeviceIds;
    FInputDeviceId Device;
    FPlatformUserId User = PLATFORMUSERID_NONE;
    FName DescribedModel;
    bool bConnected = false;

    TArray<FHeldKey> Keys;
    FFXControllerState Sent;
    FForceFeedbackValues ForceFeedback;

    float InitialRepeatDelay = 0.2f;
    float RepeatDelay = 0.1f;
};
