#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FFXMenuOption.generated.h"

class UBorder;
class UFFXKeyGlyph;
class UTextBlock;

// Bot: One line of a plain vertical menu, highlighted while focused. The mouse focuses it by hovering and chooses it by
// clicking; for the keys, the menu holding it calls Choose.
UCLASS()
class UFFXMenuOption : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetLabel(const FText& Label);

    // Bot: For options side by side, whose labels sit in the middle.
    void CenterLabel();

    // Bot: The key that chooses it whatever is highlighted, shown before the label; none shows nothing.
    void SetKey(const FKey& Key);

    // Bot: Off where no key chooses the highlighted option.
    void SetHighlightShown(bool bShown);

    void Choose() { OnChosen.ExecuteIfBound(); }

    FSimpleDelegate OnChosen;

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void ShowHighlight();

    UPROPERTY()
    TObjectPtr<UBorder> Highlight;

    UPROPERTY()
    TObjectPtr<UFFXKeyGlyph> Glyph;

    UPROPERTY()
    TObjectPtr<UTextBlock> LabelText;

    bool bInFocusPath = false;
    bool bHighlightShown = true;
};
