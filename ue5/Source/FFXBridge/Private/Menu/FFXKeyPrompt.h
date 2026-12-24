#pragma once

#include "CoreMinimal.h"
#include "Art/FFXTextStyle.h"
#include "Blueprint/UserWidget.h"
#include "FFXKeyPrompt.generated.h"

class UFFXKeyGlyph;
class UFFXMenuKeys;
class UHorizontalBox;
class UInputAction;
class UFFXText;

// Bot: The actions a prompt shows the keys of: one for the keyboard and mouse, one for a controller.
struct FFXPromptActions
{
    const UInputAction* Keyboard = nullptr;
    const UInputAction* Gamepad = nullptr;
};

// Bot: A key and what it does, for the device used last. Clicking it does it too. It never takes the focus.
UCLASS()
class UFFXKeyPrompt : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetActions(const FFXPromptActions& InActions);
    void SetLabel(const FText& Label, const FFXTextStyle& Style = FFXTextStyle::List());

    FSimpleDelegate OnChosen;

protected:
    virtual void NativeOnInitialized() override;

private:
    void ShowKey();

    UFUNCTION()
    void Choose() { OnChosen.ExecuteIfBound(); }

    UPROPERTY()
    TObjectPtr<UFFXMenuKeys> Keys;

    UPROPERTY()
    TObjectPtr<const UInputAction> KeyboardAction;

    UPROPERTY()
    TObjectPtr<const UInputAction> GamepadAction;

    UPROPERTY()
    TObjectPtr<UFFXKeyGlyph> Glyph;

    UPROPERTY()
    TObjectPtr<UHorizontalBox> Line;

    // Bot: Null while it shows a key alone.
    UPROPERTY()
    TObjectPtr<UFFXText> LabelText;
};
