#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Info.h"
#include "FFXWindSource.generated.h"

class UFFXWindComponent;
class UWindDirectionalSourceComponent;

// A Wind Directional Source that blows as FFX's wind does. A level that lights its room places one to keep FFX's wind.
UCLASS(ClassGroup = (FFX), DisplayName = "FFX Wind Source", showcategories = (Rendering, Transformation, DataLayers))
class FFXBRIDGE_API AFFXWindSource : public AInfo
{
    GENERATED_BODY()

public:
    AFFXWindSource();

private:
    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UWindDirectionalSourceComponent> Source;

    UPROPERTY(VisibleAnywhere, Category = "FFX")
    TObjectPtr<UFFXWindComponent> Wind;
};
