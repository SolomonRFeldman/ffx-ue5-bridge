#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "FFXMenu.generated.h"

// Bot: The base of every menu that can hold the menu slot, shown while UE5 pauses the game. A mod claims the slot with a
// widget Blueprint made from this class; the highest in the load order wins, and the framework's plain menu shows when
// none claims it. Escape, Start and Back resume (a Blueprint's On Handle Back Action can take Back instead), and FFX sees
// no presses while it is open. Cross, Circle and the like in the menus' comments are where FFX's defaults put their
// actions (UFFXMenuKeys). Blueprint API: append only, never rename.
UCLASS(Abstract, Blueprintable)
class FFXBRIDGE_API UFFXMenu : public UCommonActivatableWidget
{
    GENERATED_BODY()

public:
    UFFXMenu(const FObjectInitializer& ObjectInitializer);

    UFUNCTION(BlueprintCallable, Category = "FFX|Menu")
    void Resume();

protected:
    // Bot: Escape and Start.
    virtual void HandlePauseAction() { Resume(); }

    virtual void NativeOnInitialized() override;
    virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
    virtual bool NativeOnHandleBackAction() override;
};
