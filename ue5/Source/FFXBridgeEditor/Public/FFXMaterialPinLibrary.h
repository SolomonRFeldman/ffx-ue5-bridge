#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FFXMaterialPinLibrary.generated.h"

class UMaterialExpression;

// Bot: Gives generated material functions' pins fixed ids. Materials link to a pin by its id, so one made anew each time
// the content is generated would unlink every mod material using the function.
UCLASS()
class UFFXMaterialPinLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Bot: Pin is a material function's input or output expression; false for any other, or an Id that isn't a guid.
    UFUNCTION(BlueprintCallable, Category = "FFX|Content")
    static bool SetPinId(UMaterialExpression* Pin, const FString& Id);
};
