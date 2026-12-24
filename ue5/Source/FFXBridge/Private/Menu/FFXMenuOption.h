#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FFXMenuOption.generated.h"

class FFXMenuPainter;
class UFFXKeyGlyph;
class UFFXMenuArt;
class UFFXText;
class UHorizontalBox;
class USizeBox;

// Bot: One line of a plain vertical menu, on the bar FFX's title screen puts behind New Game and Load. FFX's cursor points
// at it while it is focused. The mouse focuses it by hovering and chooses it by
// clicking; for the keys, the menu holding it calls Choose.
UCLASS()
class UFFXMenuOption : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetLabel(const FText& Label);

    // Bot: For options side by side in a window, without bars, whose labels sit in the middle.
    void CenterLabel();

    // Bot: Slides it in from the left, after the Order options above it.
    void SlideIn(int32 Order);

    // Bot: The key that chooses it whatever is highlighted, shown before the label; none shows nothing.
    void SetKey(const FKey& Key);

    // Bot: Off where no key chooses the focused option.
    void SetCursorShown(bool bShown);

    void Choose() { OnChosen.ExecuteIfBound(); }

    FSimpleDelegate OnChosen;

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void Draw(FFXMenuPainter& Painter) const;
    UPROPERTY()
    TObjectPtr<const UFFXMenuArt> Art;

    UPROPERTY()
    TObjectPtr<USizeBox> Box;

    UPROPERTY()
    TObjectPtr<UHorizontalBox> Line;

    UPROPERTY()
    TObjectPtr<UFFXKeyGlyph> Glyph;

    UPROPERTY()
    TObjectPtr<UFFXText> LabelText;

    bool bInFocusPath = false;
    bool bCursorShown = true;
    bool bCentered = false;
    // Bot: Unset once it has arrived.
    TOptional<double> SlideStart;
    int32 SlideOrder = 0;
};
