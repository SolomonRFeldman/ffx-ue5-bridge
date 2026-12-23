#include "Menu/FFXQuitMenu.h"

#include "Kismet/KismetSystemLibrary.h"

#define LOCTEXT_NAMESPACE "FFXQuitMenu"

void UFFXQuitMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    // Bot: Two lines, so No and not Yes sits where the pause menu's Quit was, under the mouse that clicked it.
    AddHeading(LOCTEXT("Question", "Quit the game?\nUnsaved progress will be lost."));
    AddOption(LOCTEXT("No", "No"), FSimpleDelegate::CreateUObject(this, &UFFXQuitMenu::GoBack));
    AddOption(LOCTEXT("Yes", "Yes"), FSimpleDelegate::CreateUObject(this, &UFFXQuitMenu::Quit));
}

bool UFFXQuitMenu::NativeOnHandleBackAction()
{
    GoBack();
    return true;
}

void UFFXQuitMenu::GoBack()
{
    DeactivateWidget();
}

void UFFXQuitMenu::Quit()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

#undef LOCTEXT_NAMESPACE
