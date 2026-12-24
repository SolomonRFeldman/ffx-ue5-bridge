#pragma once

#include "CoreMinimal.h"
#include "Components/ScaleBox.h"
#include "FFXFittedPage.generated.h"

// Bot: Scales a menu's page to the screen, and keeps UE5's focus outline off what is on it, where FFX's cursor marks the choice.
UCLASS()
class UFFXFittedPage : public UScaleBox
{
    GENERATED_BODY()

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;
};
