#pragma once

#include "CoreMinimal.h"
#include "AnimGraphNode_Base.h"
#include "CharacterAnimation/Pose/FFXAnimNode_Pose.h"
#include "AnimGraphNode_FFXPose.generated.h"

// The anim graph's FFX Pose node: the FFX animation of the FFX actor this mesh's actor stands in for.
UCLASS()
class FFXBRIDGEEDITOR_API UAnimGraphNode_FFXPose : public UAnimGraphNode_Base
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "Settings")
    FFFXAnimNode_Pose Node;

    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
    virtual FText GetTooltipText() const override;
    virtual FString GetNodeCategory() const override;
    virtual FLinearColor GetNodeTitleColor() const override;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
    virtual void BakeDataDuringCompilation(FCompilerResultsLog& MessageLog) override;
};
