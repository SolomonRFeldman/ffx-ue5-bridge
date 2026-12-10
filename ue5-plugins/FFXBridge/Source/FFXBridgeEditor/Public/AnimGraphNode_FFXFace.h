#pragma once

#include "CoreMinimal.h"
#include "AnimGraphNode_Base.h"
#include "CharacterAnimation/Face/FFXAnimNode_Face.h"
#include "AnimGraphNode_FFXFace.generated.h"

// The anim graph's FFX Face node: the expressions FFX's face makes on the FFX actor this mesh's actor stands in for.
UCLASS()
class FFXBRIDGEEDITOR_API UAnimGraphNode_FFXFace : public UAnimGraphNode_Base
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "Settings")
    FFFXAnimNode_Face Node;

    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
    virtual FText GetTooltipText() const override;
    virtual FString GetNodeCategory() const override;
    virtual FLinearColor GetNodeTitleColor() const override;
};
