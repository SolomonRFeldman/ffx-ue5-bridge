#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FFXKeyGlyph.generated.h"

class UImage;
class UFFXText;

// Bot: FFX's picture of a key or button, or its name where FFX has none. A controller's button follows the controller in
// the player's hands. No key shows nothing.
UCLASS()
class UFFXKeyGlyph : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetKey(const FKey& InKey);
    void SetHeight(float InHeight);

    // Bot: The room kept after a name, which would run into what follows.
    void SetNameGap(float Gap);

protected:
    virtual void NativeOnInitialized() override;

private:
    void Refresh();

    FKey Key;
    float Height = 52.0f;

    UPROPERTY()
    TObjectPtr<UImage> Picture;

    UPROPERTY()
    TObjectPtr<UFFXText> Name;
};
