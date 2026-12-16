#include "AnimGraphNode_FFXFace.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(AnimGraphNode_FFXFace)

#define LOCTEXT_NAMESPACE "FFXBridgeEditor"

FText UAnimGraphNode_FFXFace::GetNodeTitle(ENodeTitleType::Type TitleType) const
{
    return LOCTEXT("FFXFaceTitle", "FFX Face");
}

FText UAnimGraphNode_FFXFace::GetTooltipText() const
{
    return LOCTEXT("FFXFaceTooltip", "The expressions FFX's face makes on the FFX actor this actor stands in for, as MetaHuman expression curves on Source, or on the ref pose with none. Use it in the face mesh's Anim Blueprint, after a Copy Pose From Mesh of the body with Copy Curves on, so an animation replacing FFX's motion plays its own expressions; its post-process Anim Blueprint feeds the curves to RigLogic. Only FFX's close-up models have a face to play; on the others it blinks at random. On all of them it flaps the jaw while the FFX actor talks.");
}

FString UAnimGraphNode_FFXFace::GetNodeCategory() const
{
    return TEXT("FFX");
}

FLinearColor UAnimGraphNode_FFXFace::GetNodeTitleColor() const
{
    return FLinearColor(0.2f, 0.45f, 0.8f);
}

#undef LOCTEXT_NAMESPACE
