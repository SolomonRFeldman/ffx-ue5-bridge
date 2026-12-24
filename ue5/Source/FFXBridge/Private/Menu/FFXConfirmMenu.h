#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXOptionsMenu.h"
#include "FFXConfirmMenu.generated.h"

class UFFXMenuKeys;
class UHorizontalBox;
class UTextBlock;

struct FFXConfirmation
{
    FText Question;
    FText Detail;
    FText Yes = NSLOCTEXT("FFXConfirmMenu", "Yes", "Yes");
    FText No = NSLOCTEXT("FFXConfirmMenu", "No", "No");
    TFunction<void()> OnYes;
    TFunction<void()> OnNo;
};

// Bot: Asks a question in the middle of the screen, over the menu that asks it: yes on the left, where it opens, and no on
// the right. On a controller Cross answers yes and Circle no, as shown before each. On the keyboard, which no key is shown
// for, Confirm picks the highlighted one. Escape and Start close it with neither, as the keyboard's Cancel does where
// it goes back.
UCLASS()
class UFFXConfirmMenu : public UFFXOptionsMenu
{
    GENERATED_BODY()

public:
    void Ask(FFXConfirmation InConfirmation);

protected:
    virtual void NativeOnInitialized() override;
    virtual UWidget* BuildScreen() override;
    virtual void PlaceOption(UFFXMenuOption& Option) override;
    virtual void HandleSelectAction() override;
    virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
    virtual void HandlePauseAction() override { DeactivateWidget(); }
    virtual bool NativeOnHandleBackAction() override;

private:
    void Answer(bool bYes);
    void ShowKeys();

    UPROPERTY()
    TObjectPtr<UFFXMenuKeys> Keys;

    UPROPERTY()
    TObjectPtr<UTextBlock> QuestionText;

    UPROPERTY()
    TObjectPtr<UTextBlock> DetailText;

    UPROPERTY()
    TObjectPtr<UHorizontalBox> OptionsRow;

    UPROPERTY()
    TObjectPtr<UFFXMenuOption> YesOption;

    UPROPERTY()
    TObjectPtr<UFFXMenuOption> NoOption;

    FFXConfirmation Confirmation;
};
