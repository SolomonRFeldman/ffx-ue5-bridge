#include "Input/FFXKeyNames.h"

#include "FFXControllerModels.h"
#include "GameFramework/InputDeviceSubsystem.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"

#define LOCTEXT_NAMESPACE "FFXKeyNames"

namespace
{
    using FButtonNames = TMap<FKey, FText>;

    FButtonNames WithSticksAndDPad(FButtonNames Names)
    {
        Names.Add(EKeys::Gamepad_Left2D, LOCTEXT("LeftStick", "Left stick"));
        Names.Add(EKeys::Gamepad_Right2D, LOCTEXT("RightStick", "Right stick"));
        // Bot: Copied first, as adding may move what the map holds.
        Names.Add(EKeys::Gamepad_LeftTriggerAxis, FText(Names[EKeys::Gamepad_LeftTrigger]));
        Names.Add(EKeys::Gamepad_RightTriggerAxis, FText(Names[EKeys::Gamepad_RightTrigger]));
        Names.Add(EKeys::Gamepad_DPad_Up, LOCTEXT("DPadUp", "D-pad up"));
        Names.Add(EKeys::Gamepad_DPad_Down, LOCTEXT("DPadDown", "D-pad down"));
        Names.Add(EKeys::Gamepad_DPad_Left, LOCTEXT("DPadLeft", "D-pad left"));
        Names.Add(EKeys::Gamepad_DPad_Right, LOCTEXT("DPadRight", "D-pad right"));
        return Names;
    }

    FButtonNames PlayStation(const FText& Select, const FText& Start)
    {
        return WithSticksAndDPad({
            {EKeys::Gamepad_FaceButton_Bottom, LOCTEXT("Cross", "Cross")},
            {EKeys::Gamepad_FaceButton_Right, LOCTEXT("Circle", "Circle")},
            {EKeys::Gamepad_FaceButton_Left, LOCTEXT("Square", "Square")},
            {EKeys::Gamepad_FaceButton_Top, LOCTEXT("Triangle", "Triangle")},
            {EKeys::Gamepad_LeftShoulder, LOCTEXT("L1", "L1")},
            {EKeys::Gamepad_RightShoulder, LOCTEXT("R1", "R1")},
            {EKeys::Gamepad_LeftTrigger, LOCTEXT("L2", "L2")},
            {EKeys::Gamepad_RightTrigger, LOCTEXT("R2", "R2")},
            {EKeys::Gamepad_LeftThumbstick, LOCTEXT("L3", "L3")},
            {EKeys::Gamepad_RightThumbstick, LOCTEXT("R3", "R3")},
            {EKeys::Gamepad_Special_Left, Select},
            {EKeys::Gamepad_Special_Right, Start},
        });
    }

    FButtonNames Xbox()
    {
        return WithSticksAndDPad({
            {EKeys::Gamepad_FaceButton_Bottom, LOCTEXT("XboxA", "A")},
            {EKeys::Gamepad_FaceButton_Right, LOCTEXT("XboxB", "B")},
            {EKeys::Gamepad_FaceButton_Left, LOCTEXT("XboxX", "X")},
            {EKeys::Gamepad_FaceButton_Top, LOCTEXT("XboxY", "Y")},
            {EKeys::Gamepad_LeftShoulder, LOCTEXT("LB", "LB")},
            {EKeys::Gamepad_RightShoulder, LOCTEXT("RB", "RB")},
            {EKeys::Gamepad_LeftTrigger, LOCTEXT("LT", "LT")},
            {EKeys::Gamepad_RightTrigger, LOCTEXT("RT", "RT")},
            {EKeys::Gamepad_LeftThumbstick, LOCTEXT("LeftStick", "Left stick")},
            {EKeys::Gamepad_RightThumbstick, LOCTEXT("RightStick", "Right stick")},
            {EKeys::Gamepad_Special_Left, LOCTEXT("View", "View")},
            {EKeys::Gamepad_Special_Right, LOCTEXT("Menu", "Menu")},
        });
    }

    FButtonNames Switch()
    {
        return WithSticksAndDPad({
            {EKeys::Gamepad_FaceButton_Bottom, LOCTEXT("SwitchB", "B")},
            {EKeys::Gamepad_FaceButton_Right, LOCTEXT("SwitchA", "A")},
            {EKeys::Gamepad_FaceButton_Left, LOCTEXT("SwitchY", "Y")},
            {EKeys::Gamepad_FaceButton_Top, LOCTEXT("SwitchX", "X")},
            {EKeys::Gamepad_LeftShoulder, LOCTEXT("SwitchL", "L")},
            {EKeys::Gamepad_RightShoulder, LOCTEXT("SwitchR", "R")},
            {EKeys::Gamepad_LeftTrigger, LOCTEXT("ZL", "ZL")},
            {EKeys::Gamepad_RightTrigger, LOCTEXT("ZR", "ZR")},
            {EKeys::Gamepad_LeftThumbstick, LOCTEXT("SwitchLeftStick", "Left stick")},
            {EKeys::Gamepad_RightThumbstick, LOCTEXT("SwitchRightStick", "Right stick")},
            {EKeys::Gamepad_Special_Left, LOCTEXT("Minus", "Minus")},
            {EKeys::Gamepad_Special_Right, LOCTEXT("Plus", "Plus")},
        });
    }

    const FButtonNames& ButtonNames()
    {
        static const TMap<FName, FButtonNames> ByModel = {
            {FFXControllerModels::DualSense, PlayStation(LOCTEXT("Create", "Create"), LOCTEXT("Options", "Options"))},
            {FFXControllerModels::DualShock4, PlayStation(LOCTEXT("Share", "Share"), LOCTEXT("Options", "Options"))},
            {FFXControllerModels::SwitchPro, Switch()},
            {FFXControllerModels::Xbox, Xbox()},
        };
        const FButtonNames* Found = ByModel.Find(FFXKeyNames::ControllerUsedLast());
        return Found ? *Found : ByModel[FFXControllerModels::Xbox];
    }
}

FName FFXKeyNames::ControllerUsedLast()
{
    const UInputDeviceSubsystem* Devices = UInputDeviceSubsystem::Get();
    if (!Devices) return NAME_None;
    const FPlatformUserId Player = IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser();
    return Devices->GetInputDeviceHardwareIdentifier(Devices->GetLatestDeviceOfType(Player, EHardwareDevicePrimaryType::Gamepad)).HardwareDeviceIdentifier;
}

FText FFXKeyNames::NameOf(const FKey& Key)
{
    if (Key == EKeys::Mouse2D) return LOCTEXT("Mouse", "Mouse");
    const FText* Printed = Key.IsGamepadKey() ? ButtonNames().Find(Key) : nullptr;
    return Printed ? *Printed : Key.GetDisplayName();
}

#undef LOCTEXT_NAMESPACE
