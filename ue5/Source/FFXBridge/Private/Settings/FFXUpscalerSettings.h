#pragma once

#include "CoreMinimal.h"
#include "Settings/FFXSettingSource.h"

class UFFXGameUserSettings;

// Bot: Core's upscaler (TSR, or AMD's FSR where it can run) and its quality, the share of the window's size UE5
// renders at before upscaling, shown as the resolution scale. Kept in FFX's game user settings, which apply them.
class FFXUpscalerSettings : public IFFXSettingSource
{
public:
    static const FName UpscalerKey;
    static const FName UpscalerQualityKey;
    static const FName ResolutionScaleKey;

    explicit FFXUpscalerSettings(UFFXGameUserSettings& InUserSettings) : UserSettings(InUserSettings) {}

    virtual FName GetOwner() const override;
    virtual TArray<FFFXSettingDefinition> GetSettings() const override;
    virtual bool Has(FName Key) const override;
    virtual FFFXSettingValue GetValue(FName Key) const override;
    virtual void SetValue(FName Key, const FFFXSettingValue& Value) override;
    virtual void Apply() override;

private:
    UFFXGameUserSettings& UserSettings;
};
