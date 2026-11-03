#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FFXBuiltInEffects.generated.h"

// Bot: Builds the Niagara systems the framework ships for modders to use as they are or copy. They live in the project's
// content, which isn't in this repository, so the code here is what can recreate them.
UCLASS()
class FFXBRIDGE_API UFFXBuiltInEffects : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

#if WITH_EDITOR
public:
    // Bot: Creates or replaces /Game/FFX/Effects/NS_FFXBladeTrail, a ribbon as wide as FFX's two trail points, tinted
    // with FFX's trail colour, from the parameters FFXEffectStandIn::SetTrail sets, and its additive material
    // M_FFXBladeTrail, which fades the ribbon out along its length and softens its edges. False, logged, if it fails.
    UFUNCTION(BlueprintCallable, Category = "FFX")
    static bool CreateBladeTrailSystem();
#endif
};
