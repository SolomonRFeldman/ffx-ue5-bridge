#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FFXMaterialSlotLibrary.generated.h"

class UFFXRealizedMeshComponent;

// Bot: Lists the parts of the FFX models a Blueprint claims, from Dump FFX, as material slots on its realized mesh.
UCLASS()
class UFFXMaterialSlotLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Bot: Keeps every slot with a material in it. Returns what stopped a model's parts being listed, empty when nothing did.
    UFUNCTION(BlueprintCallable, Category = "FFX|Content")
    static TArray<FString> PullSlots(UFFXRealizedMeshComponent* Component);
};
