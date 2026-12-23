#pragma once

#include "CoreMinimal.h"
#include "Menu/FFXOptionsMenu.h"
#include "FFXQuitMenu.generated.h"

// Bot: Asks before quitting the game. It opens on No; No and Circle go back.
UCLASS()
class FFXBRIDGE_API UFFXQuitMenu : public UFFXOptionsMenu
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual bool NativeOnHandleBackAction() override;

private:
    void GoBack();
    void Quit();
};
