#include "FFXSdlController.h"

#include "FFXControllerModels.h"

THIRD_PARTY_INCLUDES_START
#include <SDL3/SDL_gamepad.h>
THIRD_PARTY_INCLUDES_END

namespace
{
    // Bot: SDL's face buttons go by place, as UE5's do, so Cross, A and a Switch pad's B are all the bottom one.
    constexpr SDL_GamepadButton SdlButtons[] = {
        SDL_GAMEPAD_BUTTON_SOUTH,
        SDL_GAMEPAD_BUTTON_EAST,
        SDL_GAMEPAD_BUTTON_WEST,
        SDL_GAMEPAD_BUTTON_NORTH,
        SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,
        SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
        SDL_GAMEPAD_BUTTON_BACK,
        SDL_GAMEPAD_BUTTON_START,
        SDL_GAMEPAD_BUTTON_LEFT_STICK,
        SDL_GAMEPAD_BUTTON_RIGHT_STICK,
        SDL_GAMEPAD_BUTTON_DPAD_UP,
        SDL_GAMEPAD_BUTTON_DPAD_DOWN,
        SDL_GAMEPAD_BUTTON_DPAD_LEFT,
        SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
    };

    float ReadAxis(SDL_Gamepad& Gamepad, SDL_GamepadAxis Axis)
    {
        return FMath::Max(SDL_GetGamepadAxis(&Gamepad, Axis) / static_cast<float>(SDL_JOYSTICK_AXIS_MAX), -1.0f);
    }

    uint16 MotorSpeed(float Strength)
    {
        return static_cast<uint16>(FMath::Clamp(Strength, 0.0f, 1.0f) * MAX_uint16);
    }
}

TConstArrayView<FGamepadKeyNames::Type> FFXSdlController::ButtonKeys()
{
    static const FGamepadKeyNames::Type Keys[] = {
        FGamepadKeyNames::FaceButtonBottom,
        FGamepadKeyNames::FaceButtonRight,
        FGamepadKeyNames::FaceButtonLeft,
        FGamepadKeyNames::FaceButtonTop,
        FGamepadKeyNames::LeftShoulder,
        FGamepadKeyNames::RightShoulder,
        FGamepadKeyNames::SpecialLeft,
        FGamepadKeyNames::SpecialRight,
        FGamepadKeyNames::LeftThumb,
        FGamepadKeyNames::RightThumb,
        FGamepadKeyNames::DPadUp,
        FGamepadKeyNames::DPadDown,
        FGamepadKeyNames::DPadLeft,
        FGamepadKeyNames::DPadRight,
    };
    static_assert(UE_ARRAY_COUNT(Keys) == UE_ARRAY_COUNT(SdlButtons));
    return Keys;
}

FFXSdlController::FFXSdlController(SDL_Gamepad& InGamepad)
    : Gamepad(InGamepad)
{
}

FFXSdlController::~FFXSdlController()
{
    SDL_CloseGamepad(&Gamepad);
}

bool FFXSdlController::IsConnected() const
{
    return SDL_GamepadConnected(&Gamepad);
}

FString FFXSdlController::Name() const
{
    return UTF8_TO_TCHAR(SDL_GetGamepadName(&Gamepad));
}

FName FFXSdlController::Model() const
{
    switch (SDL_GetGamepadType(&Gamepad))
    {
    case SDL_GAMEPAD_TYPE_PS3:
    case SDL_GAMEPAD_TYPE_PS4:
        return FFXControllerModels::DualShock4;
    case SDL_GAMEPAD_TYPE_PS5:
        return FFXControllerModels::DualSense;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
        return FFXControllerModels::SwitchPro;
    default:
        return FFXControllerModels::Xbox;
    }
}

bool FFXSdlController::Read()
{
    FFXControllerState Now;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(SdlButtons); ++Index)
    {
        if (SDL_GetGamepadButton(&Gamepad, SdlButtons[Index])) Now.Buttons |= 1u << Index;
    }
    // Bot: SDL's stick Y is positive down.
    Now.Axis(EFFXControllerAxis::LeftX) = ReadAxis(Gamepad, SDL_GAMEPAD_AXIS_LEFTX);
    Now.Axis(EFFXControllerAxis::LeftY) = -ReadAxis(Gamepad, SDL_GAMEPAD_AXIS_LEFTY);
    Now.Axis(EFFXControllerAxis::RightX) = ReadAxis(Gamepad, SDL_GAMEPAD_AXIS_RIGHTX);
    Now.Axis(EFFXControllerAxis::RightY) = -ReadAxis(Gamepad, SDL_GAMEPAD_AXIS_RIGHTY);
    Now.Axis(EFFXControllerAxis::LeftTrigger) = ReadAxis(Gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    Now.Axis(EFFXControllerAxis::RightTrigger) = ReadAxis(Gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);

    const bool bUsed = Now.IsUsedSince(State);
    State = Now;
    return bUsed;
}

void FFXSdlController::Rumble(float Large, float Small, uint32 DurationMilliseconds)
{
    SDL_RumbleGamepad(&Gamepad, MotorSpeed(Large), MotorSpeed(Small), DurationMilliseconds);
}
