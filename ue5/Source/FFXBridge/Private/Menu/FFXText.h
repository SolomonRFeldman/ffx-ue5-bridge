#pragma once

#include "CoreMinimal.h"
#include "Art/FFXTextStyle.h"
#include "Components/Widget.h"
#include "FFXText.generated.h"

class SFFXText;
class UFFXMenuArt;
class UUserWidget;

// Bot: Text in FFX's font, as tall as its capitals so it centres on them. Its lines are centred on one another, and it
// greys out while it is disabled.
UCLASS()
class UFFXText : public UWidget
{
    GENERATED_BODY()

public:
    static UFFXText* Make(UUserWidget& Owner, const FFXTextStyle& InStyle = FFXTextStyle::List(), const FText& InText = FText::GetEmpty());

    void SetText(const FText& InText);

    // Bot: Before it is first shown.
    void SetStyle(const FFXTextStyle& InStyle) { Style = InStyle; }

    virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
    virtual TSharedRef<SWidget> RebuildWidget() override;

private:
    UPROPERTY()
    TObjectPtr<const UFFXMenuArt> Art;

    FFXTextStyle Style;
    FText Text;
    TSharedPtr<SFFXText> Drawn;
};
