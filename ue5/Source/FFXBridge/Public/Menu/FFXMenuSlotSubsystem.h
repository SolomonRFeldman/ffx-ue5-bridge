#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXMenuSlotSubsystem.generated.h"

class UFFXMenu;

// Bot: The one menu shown while UE5 pauses the game: the menu a mod claims the slot with, or the framework's plain menu.
UCLASS()
class FFXBRIDGE_API UFFXMenuSlotSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    void OnPauseRequested(bool bPaused);

    void Open();
    void Close();

    UPROPERTY()
    TObjectPtr<UFFXMenu> Menu;
};
