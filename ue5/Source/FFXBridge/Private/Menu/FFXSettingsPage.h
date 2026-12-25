#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FFXSettingsPage.generated.h"

class UCanvasPanel;
class FFXMenuPainter;
class UFFXMenuArt;

// Bot: What stands around the settings' rows, as in FFX's Items screen: its stone background, the help line, the tabs and the
// rules above and below the rows.
UCLASS()
class UFFXSettingsPage : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetHelp(const FText& InHelp);
    void SetTabs(TConstArrayView<FText> Titles);
    void SetActiveTab(int32 Index) { ActiveTab = Index; }

    TDelegate<void(int32)> OnTabPicked;

protected:
    virtual void NativeOnInitialized() override;

private:
    void Draw(FFXMenuPainter& Painter) const;
    float TabPitch() const;
    float TabMiddle(int32 Index) const;
    void PaintHelp(FFXMenuPainter& Painter) const;
    void PaintTabs(FFXMenuPainter& Painter) const;

    UPROPERTY()
    TObjectPtr<const UFFXMenuArt> Art;

    // Bot: Holds a button over each tab, for the mouse.
    UPROPERTY()
    TObjectPtr<UCanvasPanel> TabButtons;

    FString Help;
    double HelpShownAt = 0.0;
    TArray<FString> Tabs;
    int32 ActiveTab = 0;
};
