#include "Input/FFXInputForwarder.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "Sync/FFXSyncTrace.h"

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

void FFXInputForwarder::Update(APlayerController* PC, bool bReadRawKeys)
{
    if (!bIsConnected || !PC)
        return;

    FFXInputState State;

    // Bot: A key's down state only updates when the PlayerController ticks; its raw value updates as the event arrives.
    auto IsDown = [&](const FKey& Key)
    {
        return bReadRawKeys && PC->PlayerInput ? PC->PlayerInput->GetRawKeyValue(Key) != 0.0f : PC->IsInputKeyDown(Key);
    };

    // KeyboardKeys is checked in addition to GamepadKey, never in place of it, so a real
    // gamepad and keyboard both work at once.
    auto SetBtn = [&](EFFXInputButton Button, const FKey& GamepadKey, std::initializer_list<FKey> KeyboardKeys)
    {
        bool bDown = IsDown(GamepadKey);
        for (const FKey& Key : KeyboardKeys)
        {
            if (Key.IsValid() && IsDown(Key))
            {
                bDown = true;
                break;
            }
        }
        State.SetButton(Button, bDown);
    };

    SetBtn(EFFXInputButton::Cross, EKeys::Gamepad_FaceButton_Bottom, {EKeys::Enter, EKeys::E});
    SetBtn(EFFXInputButton::Circle, EKeys::Gamepad_FaceButton_Right, {EKeys::BackSpace, EKeys::B});
    SetBtn(EFFXInputButton::Square, EKeys::Gamepad_FaceButton_Left, {EKeys::R});
    SetBtn(EFFXInputButton::Triangle, EKeys::Gamepad_FaceButton_Top, {EKeys::SpaceBar, EKeys::I});
    SetBtn(EFFXInputButton::L1, EKeys::Gamepad_LeftShoulder, {EKeys::Q});
    SetBtn(EFFXInputButton::R1, EKeys::Gamepad_RightShoulder, {});
    SetBtn(EFFXInputButton::Select, EKeys::Gamepad_Special_Left, {EKeys::X});
    SetBtn(EFFXInputButton::Start, EKeys::Gamepad_Special_Right, {EKeys::Z});
    SetBtn(EFFXInputButton::L3, EKeys::Gamepad_LeftThumbstick, {});
    SetBtn(EFFXInputButton::R3, EKeys::Gamepad_RightThumbstick, {});
    // Keyboard movement maps to the d-pad (digital), not the stick - this is what most PS2-era
    // menus/fields actually read, and it avoids synthesizing a fake analog value from a key
    // that's fundamentally either-on-or-off.
    SetBtn(EFFXInputButton::DPadUp, EKeys::Gamepad_DPad_Up, {EKeys::W, EKeys::Up});
    SetBtn(EFFXInputButton::DPadRight, EKeys::Gamepad_DPad_Right, {EKeys::D, EKeys::Right});
    SetBtn(EFFXInputButton::DPadDown, EKeys::Gamepad_DPad_Down, {EKeys::S, EKeys::Down});
    SetBtn(EFFXInputButton::DPadLeft, EKeys::Gamepad_DPad_Left, {EKeys::A, EKeys::Left});

    float LeftTrigger = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftTriggerAxis);
    float RightTrigger = PC->GetInputAnalogKeyState(EKeys::Gamepad_RightTriggerAxis);
    State.SetButton(EFFXInputButton::L2, LeftTrigger > 0.3f);
    State.SetButton(EFFXInputButton::R2, RightTrigger > 0.3f);

    const uint32 RealButtonMask = State.ButtonMask;
    State.ButtonMask |= FFXSyncTrace::ProbeButtonMask();
    Writer.Write(State);
    FFXSyncTrace::Mark(EFFXSyncTraceEvent::UeInputWrite, Writer.GetFrameCounter(), State.ButtonMask, RealButtonMask);
}
