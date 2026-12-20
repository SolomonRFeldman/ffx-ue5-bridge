#pragma once

#include "CoreMinimal.h"
#include "AnimGraphNode_SkeletalControlBase.h"
#include "CharacterAnimation/HandsOn/FFXAnimNode_HandsOnItem.h"
#include "AnimGraphNode_FFXHandsOnItem.generated.h"

// Bot: The anim graph's FFX Hands On Item IK node: the character's right hand on an item FFX draws.
UCLASS()
class FFXBRIDGEEDITOR_API UAnimGraphNode_FFXHandsOnItem : public UAnimGraphNode_SkeletalControlBase
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "Settings")
    FFFXAnimNode_HandsOnItem Node;

    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
    virtual FText GetTooltipText() const override;
    virtual FString GetNodeCategory() const override;

protected:
    virtual FText GetControllerDescription() const override;
    virtual const FAnimNode_SkeletalControlBase* GetNode() const override { return &Node; }
};
