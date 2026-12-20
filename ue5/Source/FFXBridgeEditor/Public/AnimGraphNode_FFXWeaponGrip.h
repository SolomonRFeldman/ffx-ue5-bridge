#pragma once

#include "CoreMinimal.h"
#include "AnimGraphNode_SkeletalControlBase.h"
#include "CharacterAnimation/Grip/FFXAnimNode_WeaponGrip.h"
#include "AnimGraphNode_FFXWeaponGrip.generated.h"

// The anim graph's FFX Weapon Grip node: the character's left hand on the weapon FFX gives it.
UCLASS()
class FFXBRIDGEEDITOR_API UAnimGraphNode_FFXWeaponGrip : public UAnimGraphNode_SkeletalControlBase
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "Settings")
    FFFXAnimNode_WeaponGrip Node;

    virtual FText GetNodeTitle(ENodeTitleType::Type TitleType) const override;
    virtual FText GetTooltipText() const override;
    virtual FString GetNodeCategory() const override;

protected:
    virtual FText GetControllerDescription() const override;
    virtual const FAnimNode_SkeletalControlBase* GetNode() const override { return &Node; }
};
