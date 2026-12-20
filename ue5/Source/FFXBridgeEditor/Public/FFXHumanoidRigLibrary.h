#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FFXHumanoidRigLibrary.generated.h"

class UIKRigDefinition;

// Bot: Fills IK_FFX_Humanoid for the content scripts, which have no FFX model to take a skeleton from.
UCLASS()
class UFFXHumanoidRigLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Bot: Gives an empty rig the canonical humanoid's pelvis and chains; false when the rig refuses one.
    UFUNCTION(BlueprintCallable, Category = "FFX|Content")
    static bool AddHumanoidChains(UIKRigDefinition* Rig);
};
