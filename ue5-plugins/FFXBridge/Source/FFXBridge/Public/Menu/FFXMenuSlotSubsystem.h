#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXMenuSlotSubsystem.generated.h"

class UCommonActivatableWidget;

// Bot: The one menu shown while the game is paused, for now always the framework's plain menu. A CommonUI activatable
// widget, which takes UI input from the game while it's open.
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
    TSubclassOf<UCommonActivatableWidget> MenuClass;

    UPROPERTY()
    TObjectPtr<UCommonActivatableWidget> Menu;
};
