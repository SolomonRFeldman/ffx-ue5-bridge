#include "AnimGraphNode_FFXHandsOnHumanoid.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AnimGraphNode_FFXHandsOnHumanoid)

#define LOCTEXT_NAMESPACE "FFXBridgeEditor"

FText UAnimGraphNode_FFXHandsOnHumanoid::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
    return LOCTEXT("FFXHandsOnHumanoidTitle", "FFX Hands On Humanoid IK");
}

FText UAnimGraphNode_FFXHandsOnHumanoid::GetTooltipText() const
{
    return LOCTEXT("FFXHandsOnHumanoidTooltip", "While a field script holds the player (a scene, a talk or a chest), lands the hands on the bodies FFX's hands touch, on their stand-ins or on FFX's own. Place it after FFX Pose and before FFX Weapon Grip, in component space.");
}

FString UAnimGraphNode_FFXHandsOnHumanoid::GetNodeCategory() const
{
    return TEXT("FFX");
}

FText UAnimGraphNode_FFXHandsOnHumanoid::GetControllerDescription() const
{
    return LOCTEXT("FFXHandsOnHumanoidDescription", "FFX Hands On Humanoid IK");
}

#undef LOCTEXT_NAMESPACE
