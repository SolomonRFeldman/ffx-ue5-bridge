#pragma once

#include "CoreMinimal.h"
#include "AnimGraphNode_SkeletalControlBase.h"
#include "CharacterAnimation/HandsOn/FFXAnimNode_HandsOnHumanoid.h"
#include "AnimGraphNode_FFXHandsOnHumanoid.generated.h"

// Bot: The anim graph's FFX Hands On Humanoid IK node: the character's hands on the bodies FFX's hands touch.
UCLASS()
class FFXBRIDGEEDITOR_API UAnimGraphNode_FFXHandsOnHumanoid : public UAnimGraphNode_SkeletalControlBase
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "Settings")
    FFFXAnimNode_HandsOnHumanoid Node;

    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
    virtual FText GetTooltipText() const override;
    virtual FString GetNodeCategory() const override;

protected:
    virtual FText GetControllerDescription() const override;
    virtual const FAnimNode_SkeletalControlBase* GetNode() const override { return &Node; }
};
