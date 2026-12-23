#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "FFXHudLayout.generated.h"

// Bot: The CommonUI layer under the menu while a game is in play: no visuals, game input, and Escape and Start pause.
UCLASS()
class FFXBRIDGE_API UFFXHudLayout : public UCommonActivatableWidget
{
    GENERATED_BODY()

public:
    UFFXHudLayout(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void NativeOnInitialized() override;
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;

private:
    void HandlePauseAction();
};
