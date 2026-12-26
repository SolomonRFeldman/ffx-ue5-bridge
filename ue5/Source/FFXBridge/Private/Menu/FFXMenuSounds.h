#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "FFXMenuSounds.generated.h"

class USoundBase;
class USoundWavePCMBuffer;
class UUserWidget;

enum class EFFXMenuSound : uint8
{
    Move,
    Confirm,
    Refused,
    Cancel,
};

// Bot: Plays FFX's own menu sounds, read from the player's install, at the level its sound effects are set to. One that
// couldn't be read is logged and stays silent.
UCLASS()
class UFFXMenuSounds : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static void Play(const UUserWidget& Widget, EFFXMenuSound Sound);

    // Bot: One of UE5's, at the same level. None is silent.
    static void Play(const UUserWidget& Widget, USoundBase* Sound);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

private:
    // Bot: By FFX's number for each.
    UPROPERTY()
    TMap<FString, TObjectPtr<USoundWavePCMBuffer>> Sounds;
};
