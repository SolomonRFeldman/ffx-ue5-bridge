#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "FFXGameAudioComponent.generated.h"

class FFXGameAudioRing;

// Bot: Plays FFX's sound: the mod's mix of everything FFX plays, read from the game audio ring one mixer callback at
// a time. Unspatialized and unaffected by UE5's pause, as FFX pauses its own sound.
UCLASS(ClassGroup = FFX, meta = (BlueprintSpawnableComponent))
class FFXBRIDGE_API UFFXGameAudioComponent : public USynthComponent
{
    GENERATED_BODY()

public:
    UFFXGameAudioComponent(const FObjectInitializer& ObjectInitializer);

protected:
    virtual bool Init(int32& SampleRate) override;
    virtual ISoundGeneratorPtr CreateSoundGenerator(const FSoundGeneratorInitParams& InParams) override;

private:
    TSharedPtr<FFXGameAudioRing, ESPMode::ThreadSafe> Ring;
};
