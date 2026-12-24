#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXPlainButton.h"
#include "FFXMenuTabButton.generated.h"

// Bot: A tab's button; the keys beside the tabs step through them.
UCLASS()
class UFFXMenuTabButton : public UFFXPlainButton
{
    GENERATED_BODY()

public:
    UFFXMenuTabButton() { OnClicked.AddDynamic(this, &UFFXMenuTabButton::Pick); }

    int32 Index = INDEX_NONE;
    TDelegate<void(int32)> OnPicked;

private:
    UFUNCTION()
    void Pick() { OnPicked.ExecuteIfBound(Index); }
};
