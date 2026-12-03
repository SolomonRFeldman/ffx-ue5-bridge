#pragma once

#include "CoreMinimal.h"
#include "Settings/FFXSettingSource.h"

// Bot: Settings an owner registers one at a time, as a Blueprint mod does. Values save in GameUserSettings.ini, in a
// section of the owner's own.
class FFXRegisteredSettings : public IFFXSettingSource
{
public:
    explicit FFXRegisteredSettings(FName InOwner) : Owner(InOwner) {}

    // Bot: Starts the setting at its saved value, or its default when none is saved or it is no longer allowed.
    void Add(const FFFXSettingDefinition& Definition);

    virtual FName GetOwner() const override { return Owner; }
    virtual TArray<FFFXSettingDefinition> GetSettings() const override { return Settings; }
    virtual bool Has(FName Key) const override { return Values.Contains(Key); }
    virtual FFFXSettingValue GetValue(FName Key) const override;
    virtual void SetValue(FName Key, const FFFXSettingValue& Value) override;
    virtual void Apply() override;

private:
    TOptional<FFFXSettingValue> ReadSaved(const FFFXSettingDefinition& Definition) const;
    FString Section() const;

    FName Owner;
    TArray<FFFXSettingDefinition> Settings;
    TMap<FName, FFFXSettingValue> Values;
};
