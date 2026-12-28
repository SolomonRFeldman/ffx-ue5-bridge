#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXSoundSubsystem.generated.h"

class FFFXSoundState;

// A sound effect as FFX starts it. One that FFX starts after a delay comes as it asks for it.
USTRUCT(BlueprintType)
struct FFFXSoundEffect
{
    GENERATED_BODY()

    // FFX's own number for it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Id = 0;

    // From 0 to 1.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Volume = 1.0f;

    // From -1 to 1, 0 in the middle.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Pan = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXMusicEvent, int32, Track);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXSoundEffectEvent, const FFFXSoundEffect&, SoundEffect);

// The music FFX plays and the sound effects it starts, by FFX's own numbers for them. Voices are the dialogue's.
UCLASS(MinimalAPI)
class UFFXSoundSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // The track that is on. False when there is none.
    UFUNCTION(BlueprintPure, Category = "FFX|Sound")
    FFXBRIDGE_API bool GetMusicTrack(int32& Track) const;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Sound")
    FFFXMusicEvent OnMusicStarted;

    // It ended or gave way to another track.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Sound")
    FFFXMusicEvent OnMusicStopped;

    // Fires for every one, the menus' too, several in one update where FFX starts them so.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Sound")
    FFFXSoundEffectEvent OnSoundEffectStarted;

private:
    void RaiseMusic(bool bSameGame);

    TPimplPtr<FFFXSoundState> State;
};
