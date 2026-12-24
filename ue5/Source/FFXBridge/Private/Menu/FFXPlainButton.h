#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "FFXPlainButton.generated.h"

// Bot: A button showing only its content, for the mouse: the keys have ways of their own to do what it does.
UCLASS()
class UFFXPlainButton : public UButton
{
    GENERATED_BODY()

public:
    UFFXPlainButton()
    {
        InitIsFocusable(false);
        SetBackgroundColor(FLinearColor::Transparent);
    }
};
