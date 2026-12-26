#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InputCoreTypes.h"
#include "FFXKeyPrompt.generated.h"

class UFFXKeyGlyph;
class UHorizontalBox;
class UFFXMenuKeys;
class UInputAction;
class UFFXText;
struct FFXTextStyle;

// Bot: The actions a prompt shows the keys of: one for the keyboard and mouse, one for a controller.
struct FFXPromptActions
{
    const UInputAction* Keyboard = nullptr;
    const UInputAction* Gamepad = nullptr;
};

// Bot: The keys a prompt always shows, all of them side by side: those of the keyboard and mouse, and a controller's.
struct FFXPromptKeys
{
    TArray<FKey> Keyboard;
    TArray<FKey> Gamepad;
};

// Bot: A key, or several, and what they do, for the device used last. Clicking it does it too. It never takes the focus.
UCLASS()
class UFFXKeyPrompt : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetActions(const FFXPromptActions& InActions);
    void SetKeys(const FFXPromptKeys& InKeys);
    void SetLabel(const FText& Label);
    void SetTextStyle(const FFXTextStyle& Style);

    FSimpleDelegate OnChosen;

protected:
    virtual void NativeOnInitialized() override;

private:
    void ShowKeys();
    TArray<FKey> KeysToShow() const;

    UFUNCTION()
    void Choose() { OnChosen.ExecuteIfBound(); }

    UPROPERTY()
    TObjectPtr<UFFXMenuKeys> Keys;

    UPROPERTY()
    TObjectPtr<const UInputAction> KeyboardAction;

    UPROPERTY()
    TObjectPtr<const UInputAction> GamepadAction;

    // Bot: In place of the actions' keys.
    TOptional<FFXPromptKeys> FixedKeys;

    UPROPERTY()
    TArray<TObjectPtr<UFFXKeyGlyph>> Glyphs;

    UPROPERTY()
    TObjectPtr<UHorizontalBox> GlyphLine;

    // Bot: Collapsed while it shows a key alone.
    UPROPERTY()
    TObjectPtr<UFFXText> LabelText;
};
