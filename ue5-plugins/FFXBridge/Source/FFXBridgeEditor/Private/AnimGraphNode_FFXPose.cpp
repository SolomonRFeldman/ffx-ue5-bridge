#include "AnimGraphNode_FFXPose.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AnimGraphNode_FFXPose)

#define LOCTEXT_NAMESPACE "FFXBridgeEditor"

FText UAnimGraphNode_FFXPose::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
    return LOCTEXT("FFXPoseTitle", "FFX Pose");
}

FText UAnimGraphNode_FFXPose::GetTooltipText() const
{
    return LOCTEXT("FFXPoseTooltip", "The FFX animation of the FFX actor this actor stands in for, retargeted onto this mesh. Holds the ref pose in previews.");
}

FString UAnimGraphNode_FFXPose::GetNodeCategory() const
{
    return TEXT("FFX");
}

FLinearColor UAnimGraphNode_FFXPose::GetNodeTitleColor() const
{
    return FLinearColor(0.2f, 0.45f, 0.8f);
}

#undef LOCTEXT_NAMESPACE
