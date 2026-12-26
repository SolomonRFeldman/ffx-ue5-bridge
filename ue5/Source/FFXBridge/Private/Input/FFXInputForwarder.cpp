#include "Input/FFXInputForwarder.h"

#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Input/FFXKeyboardCodes.h"
#include "Input/FFXPadButtons.h"

bool FFXInputForwarder::Open()
{
    bIsConnected = Writer.Open();
    return bIsConnected;
}

void FFXInputForwarder::Close()
{
    Writer.Close();
    bIsConnected = false;
}

void FFXInputForwarder::Update(APlayerController* PC, TConstArrayView<FKey> WithheldKeys)
{
    if (!bIsConnected || !PC || !PC->PlayerInput)
        return;

    const UPlayerInput& Input = *PC->PlayerInput;
    FFXInputState State;

    // Bot: While paused the photo mode's keys reach UE5's player too.
    const bool bPaused = PC->IsPaused();

    // Bot: Raw values, which update as input events arrive; a key's down state only updates when the PlayerController
    // ticks, after FFX's frame has been released.
    const auto IsForwarded = [&](const FKey& Key)
    {
        return !bPaused && Input.GetRawKeyValue(Key) != 0.0f && !WithheldKeys.Contains(Key);
    };

    for (const FFXPadButtonKey& Each : FFXPadButtons::All())
    {
        if (IsForwarded(Each.Key)) State.PressButton(Each.Button);
    }

    // Bot: Processed values carry UE5's axis dead zone (Project Settings > Input), standing in for the one FFX's own stick
    // read applies. UE5's stick Y is +1 up, FFX's -1 up.
    if (!bPaused)
    {
        State.SetStick(EFFXStickAxis::LeftX, Input.GetKeyValue(EKeys::Gamepad_LeftX));
        State.SetStick(EFFXStickAxis::LeftY, -Input.GetKeyValue(EKeys::Gamepad_LeftY));
        State.SetStick(EFFXStickAxis::RightX, Input.GetKeyValue(EKeys::Gamepad_RightX));
        State.SetStick(EFFXStickAxis::RightY, -Input.GetKeyValue(EKeys::Gamepad_RightY));
    }

    for (const FFXKeyboardCode& Each : FFXKeyboardCodes::All())
    {
        if (IsForwarded(Each.Key)) State.PressKey(Each.Code - FFXKeyboardCodes::First);
    }

    Writer.Write(State);
}
