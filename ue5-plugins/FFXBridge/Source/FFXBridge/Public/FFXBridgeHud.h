#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FFXSharedData.h"
#include "FFXBridgeHud.generated.h"

UCLASS()
class FFXBRIDGE_API AFFXBridgeHud : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

    void SetReader(FFXSharedMemoryReader* InReader) { Reader = InReader; }

private:
    FFXSharedMemoryReader* Reader = nullptr;

    FLinearColor GetColorForElement(const FFXUIElement& Elem) const;
    void DrawElement(const FFXUIElement& Elem, float ScaleX, float ScaleY);
};
