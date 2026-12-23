#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "FFXMenu.generated.h"

// Bot: The base of every menu that can hold the menu slot, shown while the game is paused. A mod claims the slot with a
// widget Blueprint made from this class; the highest in the load order wins, and the framework's plain menu shows when
// none claims it. Escape, Start and Circle resume (a Blueprint's On Handle Back Action can take Circle instead), and
// FFX sees no presses while it is open. Blueprint API: append only, never rename.
UCLASS(Abstract, Blueprintable)
class FFXBRIDGE_API UFFXMenu : public UCommonActivatableWidget
{
    GENERATED_BODY()

public:
    UFFXMenu(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category = "FFX|Menu")
    void Resume();

protected:
    virtual void NativeOnInitialized() override;
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
    virtual bool NativeOnHandleBackAction() override;
};
