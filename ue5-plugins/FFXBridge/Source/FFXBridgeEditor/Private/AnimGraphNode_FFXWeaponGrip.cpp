#include "AnimGraphNode_FFXWeaponGrip.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AnimGraphNode_FFXWeaponGrip)

#define LOCTEXT_NAMESPACE "FFXBridgeEditor"

FText UAnimGraphNode_FFXWeaponGrip::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
    return LOCTEXT("FFXWeaponGripTitle", "FFX Weapon Grip");
}

FText UAnimGraphNode_FFXWeaponGrip::GetTooltipText() const
{
    return LOCTEXT("FFXWeaponGripTooltip", "Turns the weapon hand so the weapon it holds keeps FFX's angle, and reaches the off arm to the weapon where FFX's off hand takes it. Place it after FFX Pose, in component space.");
}

FString UAnimGraphNode_FFXWeaponGrip::GetNodeCategory() const
{
    return TEXT("FFX");
}

FText UAnimGraphNode_FFXWeaponGrip::GetControllerDescription() const
{
    return LOCTEXT("FFXWeaponGripDescription", "FFX Weapon Grip");
}

#undef LOCTEXT_NAMESPACE
