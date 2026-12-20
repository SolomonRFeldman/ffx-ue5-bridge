#include "AnimGraphNode_FFXHandsOnItem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AnimGraphNode_FFXHandsOnItem)

#define LOCTEXT_NAMESPACE "FFXBridgeEditor"

FText UAnimGraphNode_FFXHandsOnItem::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
    return LOCTEXT("FFXHandsOnItemTitle", "FFX Hands On Item IK");
}

FText UAnimGraphNode_FFXHandsOnItem::GetTooltipText() const
{
    return LOCTEXT("FFXHandsOnItemTooltip", "Brings the right hand onto FFX's point 5 while an item FFX draws itself hangs there, such as a sphere no stand-in replaces. Place it after FFX Pose and FFX Hands On Humanoid IK, and before FFX Weapon Grip, in component space.");
}

FString UAnimGraphNode_FFXHandsOnItem::GetNodeCategory() const
{
    return TEXT("FFX");
}

FText UAnimGraphNode_FFXHandsOnItem::GetControllerDescription() const
{
    return LOCTEXT("FFXHandsOnItemDescription", "FFX Hands On Item IK");
}

#undef LOCTEXT_NAMESPACE
