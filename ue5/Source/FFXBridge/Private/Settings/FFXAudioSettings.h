#pragma once

#include "CoreMinimal.h"
#include "Settings/FFXSettingSource.h"

class UFFXGameUserSettings;
enum class EFFXVolume : uint8;

// Bot: Core's Audio page: Master, Music, Voice and SFX, as percentages kept in FFX's game user settings. Applying them
// is the audio levels subsystem's, on each change.
class FFXAudioSettings : public IFFXSettingSource
{
public:
    explicit FFXAudioSettings(UFFXGameUserSettings& InUserSettings) : UserSettings(InUserSettings) {}

    static bool IsVolumeKey(FName Key);

    virtual FName GetOwner() const override;
    virtual TArray<FFFXSettingDefinition> GetSettings() const override;
    virtual bool Has(FName Key) const override { return IsVolumeKey(Key); }
    virtual FFFXSettingValue GetValue(FName Key) const override;
    virtual void SetValue(FName Key, const FFFXSettingValue& Value) override;
    virtual void Apply() override;

private:
    UFFXGameUserSettings& UserSettings;
};
