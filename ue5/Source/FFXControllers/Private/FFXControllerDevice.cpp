#include "FFXControllerDevice.h"

#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "GenericPlatform/InputDeviceRegistry.h"
#include "HAL/PlatformTime.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    // Bot: XInput.h's dead zones, which Epic's XInput device uses.
    constexpr float LeftStickDeadZone = 7849.0f / 32767.0f;
    constexpr float RightStickDeadZone = 8689.0f / 32767.0f;
    constexpr float TriggerThreshold = 30.0f / 255.0f;

    const FName InterfaceName(TEXT("FFXControllers"));
    constexpr int32 OnlyDevice = 0;
}

FFXControllerDevice::FFXControllerDevice(const TSharedRef<FGenericApplicationMessageHandler>& InMessageHandler, TUniquePtr<FFXSdlControllers> InControllers)
    : MessageHandler(InMessageHandler)
    , Controllers(MoveTemp(InControllers))
    , Device(DeviceIds.GetOrCreateDeviceId(OnlyDevice))
{
    GConfig->GetFloat(TEXT("/Script/Engine.InputSettings"), TEXT("InitialButtonRepeatDelay"), InitialRepeatDelay, GInputIni);
    GConfig->GetFloat(TEXT("/Script/Engine.InputSettings"), TEXT("ButtonRepeatDelay"), RepeatDelay, GInputIni);

    for (const FGamepadKeyNames::Type& Key : FFXSdlController::ButtonKeys()) Keys.Add({Key});
    Keys.Append({
        {FGamepadKeyNames::LeftTriggerThreshold},
        {FGamepadKeyNames::RightTriggerThreshold},
        {FGamepadKeyNames::LeftStickUp},
        {FGamepadKeyNames::LeftStickDown},
        {FGamepadKeyNames::LeftStickLeft},
        {FGamepadKeyNames::LeftStickRight},
        {FGamepadKeyNames::RightStickUp},
        {FGamepadKeyNames::RightStickDown},
        {FGamepadKeyNames::RightStickLeft},
        {FGamepadKeyNames::RightStickRight},
    });
}

void FFXControllerDevice::SendControllerEvents()
{
    Controllers->Poll();
    if (Controllers->IsAnyConnected())
    {
        Describe();
        if (!bConnected) Connect();
        const FPlatformUserId Owner = IPlatformInputDeviceMapper::Get().GetUserForInputDevice(Device);
        if (Owner.IsValid()) User = Owner;
        Send(Controllers->GetState());
    }
    else if (bConnected)
    {
        // Bot: Releases everything held, before the device leaves its player.
        Send(FFXControllerState());
        Disconnect();
    }
}

// Bot: Tells UE5 which controller this is, again whenever the player picks up another.
void FFXControllerDevice::Describe()
{
    const FName Model = Controllers->GetModel();
    if (Model == DescribedModel) return;
    DescribedModel = Model;

    FInputDeviceDescriptor Descriptor;
    Descriptor.InputDeviceName = InterfaceName;
    Descriptor.HardwareDeviceHandle = Device;
    Descriptor.HardwareDeviceIdentifier = Model;
    FInputDeviceRegistry::RegisterDevice(Descriptor);
}

void FFXControllerDevice::Connect()
{
    bConnected = true;
    IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
    User = Mapper.GetPlatformUserForNewlyConnectedDevice();
    Mapper.Internal_MapInputDeviceToUser(Device, User, EInputDeviceConnectionState::Connected);
}

void FFXControllerDevice::Disconnect()
{
    bConnected = false;
    IPlatformInputDeviceMapper& Mapper = IPlatformInputDeviceMapper::Get();
    Mapper.Internal_MapInputDeviceToUser(Device, Mapper.GetUserForUnpairedInputDevices(), EInputDeviceConnectionState::Disconnected);
}

void FFXControllerDevice::Send(const FFXControllerState& State)
{
    SendAxis(FGamepadKeyNames::LeftAnalogX, EFFXControllerAxis::LeftX, State, LeftStickDeadZone);
    SendAxis(FGamepadKeyNames::LeftAnalogY, EFFXControllerAxis::LeftY, State, LeftStickDeadZone);
    SendAxis(FGamepadKeyNames::RightAnalogX, EFFXControllerAxis::RightX, State, RightStickDeadZone);
    SendAxis(FGamepadKeyNames::RightAnalogY, EFFXControllerAxis::RightY, State, RightStickDeadZone);
    SendAxis(FGamepadKeyNames::LeftTriggerAnalog, EFFXControllerAxis::LeftTrigger, State, TriggerThreshold);
    SendAxis(FGamepadKeyNames::RightTriggerAnalog, EFFXControllerAxis::RightTrigger, State, TriggerThreshold);
    Sent = State;

    const float LeftX = State.Axis(EFFXControllerAxis::LeftX), LeftY = State.Axis(EFFXControllerAxis::LeftY);
    const float RightX = State.Axis(EFFXControllerAxis::RightX), RightY = State.Axis(EFFXControllerAxis::RightY);
    const bool Analog[] = {
        State.Axis(EFFXControllerAxis::LeftTrigger) > TriggerThreshold,
        State.Axis(EFFXControllerAxis::RightTrigger) > TriggerThreshold,
        LeftY > LeftStickDeadZone,
        LeftY < -LeftStickDeadZone,
        LeftX < -LeftStickDeadZone,
        LeftX > LeftStickDeadZone,
        RightY > RightStickDeadZone,
        RightY < -RightStickDeadZone,
        RightX < -RightStickDeadZone,
        RightX > RightStickDeadZone,
    };

    const int32 Buttons = FFXSdlController::ButtonKeys().Num();
    check(Keys.Num() == Buttons + UE_ARRAY_COUNT(Analog));
    for (int32 Index = 0; Index < Keys.Num(); ++Index)
    {
        SendKey(Keys[Index], Index < Buttons ? (State.Buttons & (1u << Index)) != 0 : Analog[Index - Buttons]);
    }
}

void FFXControllerDevice::SendAxis(const FGamepadKeyNames::Type& Key, EFFXControllerAxis Axis, const FFXControllerState& State, float DeadZone)
{
    const float Value = State.Axis(Axis);
    if (Value != Sent.Axis(Axis) || FMath::Abs(Value) > DeadZone) MessageHandler->OnControllerAnalog(Key, User, Device, Value);
}

void FFXControllerDevice::SendKey(FHeldKey& Key, bool bHeld)
{
    const double Now = FPlatformTime::Seconds();
    if (bHeld != Key.bHeld)
    {
        Key.bHeld = bHeld;
        Key.NextRepeatSeconds = Now + InitialRepeatDelay;
        if (bHeld) MessageHandler->OnControllerButtonPressed(Key.Key, User, Device, false);
        else MessageHandler->OnControllerButtonReleased(Key.Key, User, Device, false);
    }
    else if (bHeld && Key.NextRepeatSeconds <= Now)
    {
        Key.NextRepeatSeconds = Now + RepeatDelay;
        MessageHandler->OnControllerButtonPressed(Key.Key, User, Device, true);
    }
}

void FFXControllerDevice::SetChannelValue(int32 ControllerId, FForceFeedbackChannelType ChannelType, float Value)
{
    FForceFeedbackValues Values = ForceFeedback;
    switch (ChannelType)
    {
    case FForceFeedbackChannelType::LEFT_LARGE: Values.LeftLarge = Value; break;
    case FForceFeedbackChannelType::LEFT_SMALL: Values.LeftSmall = Value; break;
    case FForceFeedbackChannelType::RIGHT_LARGE: Values.RightLarge = Value; break;
    case FForceFeedbackChannelType::RIGHT_SMALL: Values.RightSmall = Value; break;
    }
    SetChannelValues(ControllerId, Values);
}

void FFXControllerDevice::SetChannelValues(int32 ControllerId, const FForceFeedbackValues& Values)
{
    ForceFeedback = Values;
    Controllers->SetRumble(FMath::Max(Values.LeftLarge, Values.RightLarge), FMath::Max(Values.LeftSmall, Values.RightSmall));
}
