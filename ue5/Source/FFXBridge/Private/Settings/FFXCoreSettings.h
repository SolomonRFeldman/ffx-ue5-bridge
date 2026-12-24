#pragma once

#include "CoreMinimal.h"
#include "Settings/FFXSettingSource.h"

class UFFXGameUserSettings;

// Bot: Core's display and graphics settings (display mode, active monitor, resolution, frame cap, graphics quality),
// kept in UE5's game user settings and applied through them.
class FFXCoreSettings : public IFFXSettingSource
{
public:
    static const FName DisplayModeKey;
    static const FName MonitorKey;
    static const FName ResolutionKey;
    static const FName FrameCapKey;
    static const FName QualityKey;

    explicit FFXCoreSettings(UFFXGameUserSettings& InUserSettings) : UserSettings(InUserSettings) {}

    virtual FName GetOwner() const override;
    virtual TArray<FFFXSettingDefinition> GetSettings() const override;
    virtual bool Has(FName Key) const override;
    virtual FFFXSettingValue GetValue(FName Key) const override;
    virtual void SetValue(FName Key, const FFFXSettingValue& Value) override;
    virtual void Apply() override;

private:
    UFFXGameUserSettings& UserSettings;
};
