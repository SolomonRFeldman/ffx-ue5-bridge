#pragma once

#include "CoreMinimal.h"
#include "Settings/FFXSettingSource.h"

class UEnhancedInputUserSettings;
class UGameInstance;
struct FPlayerKeyMapping;

// Bot: Every owner's key bindings: each Enhanced Input player-mappable key in the first player's current key profile,
// in the first slot whose default is a keyboard key (rows with none aren't listed), on a Controls page of the mod whose content holds its input action (Core for the project's own).
// A mod makes one by giving an input action Player Mappable Key Settings and adding its mapping context with
// bNotifyUserSettings. Enhanced Input keeps and saves them.
class FFXKeyBindingSettings : public IFFXSettingSource
{
public:
    explicit FFXKeyBindingSettings(UGameInstance& InGameInstance);

    virtual FName GetOwner() const override { return NAME_None; }
    virtual TArray<FFFXSettingDefinition> GetSettings() const override;
    virtual bool Has(FName Key) const override { return KeyboardMapping(Key) != nullptr; }
    virtual FFFXSettingValue GetValue(FName Key) const override;
    virtual void SetValue(FName Key, const FFFXSettingValue& Value) override;
    virtual void Apply() override;

private:
    UEnhancedInputUserSettings* UserSettings() const;
    const FPlayerKeyMapping* KeyboardMapping(FName MappingName) const;

    UGameInstance& GameInstance;
    TMap<FName, FKey> Pending;
};
