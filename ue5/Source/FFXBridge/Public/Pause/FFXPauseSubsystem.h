#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FFXSharedMemoryChannel.h"
#include "FFXPauseSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXPausedChanged, bool, bPaused);

// Bot: Pauses UE5 and FFX together: UE5's game the standard way (SetGamePaused), and FFX through the mod, which has FFX
// pause itself as its Esc menu does. FFXBridge ticks through the pause, so the frame gate and the mirror keep running.
// Blueprint API: append only, never rename.
UCLASS()
class FFXBRIDGE_API UFFXPauseSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category = "FFX|Pause")
    void SetPaused(bool bShouldPause);

    UFUNCTION(BlueprintCallable, Category = "FFX|Pause")
    void TogglePaused() { SetPaused(!bPaused); }

    UFUNCTION(BlueprintPure, Category = "FFX|Pause")
    bool IsPaused() const { return bPaused; }

    // Bot: False before a game starts (intro, title, its New Game / Load Game menu), and while no FFX runs.
    UFUNCTION(BlueprintPure, Category = "FFX|Pause")
    bool IsFfxInPlay() const;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Pause")
    FFFXPausedChanged OnPausedChanged;

protected:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    FFXSharedMemoryChannel Channel;
    bool bPaused = false;
};
