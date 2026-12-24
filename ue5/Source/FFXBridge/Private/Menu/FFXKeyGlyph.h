#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FFXKeyGlyph.generated.h"

class UImage;
class UTextBlock;

// Bot: FFX's picture of a key or button, or its name where FFX has none. A controller's button follows the controller in
// the player's hands. No key shows nothing.
UCLASS()
class UFFXKeyGlyph : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetKey(const FKey& InKey);

protected:
    virtual void NativeOnInitialized() override;

private:
    void Refresh();

    FKey Key;

    UPROPERTY()
    TObjectPtr<UImage> Picture;

    UPROPERTY()
    TObjectPtr<UTextBlock> Name;
};
