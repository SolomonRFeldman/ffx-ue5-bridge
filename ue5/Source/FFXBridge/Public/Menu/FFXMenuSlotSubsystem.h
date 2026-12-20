#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXMenuSlotSubsystem.generated.h"

class UFFXMenu;

// Bot: The one menu shown while the game is paused: the menu a mod claims the slot with, or the framework's plain menu.
UCLASS()
class FFXBRIDGE_API UFFXMenuSlotSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    UFUNCTION()
    void OnPausedChanged(bool bPaused);

    void Open();
    void Close();

    UPROPERTY()
    TObjectPtr<UFFXMenu> Menu;
};
