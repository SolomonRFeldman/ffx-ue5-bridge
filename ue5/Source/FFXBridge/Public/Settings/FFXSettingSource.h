#pragma once

#include "CoreMinimal.h"
#include "Settings/FFXSettingDefinition.h"

// Bot: Some of one owner's settings: what they are, worked out each time a menu asks so they match the machine as it is
// then, and where their values live.
class FFXBRIDGE_API IFFXSettingSource
{
public:
    virtual ~IFFXSettingSource() = default;

    // Bot: None for a source spanning owners, whose settings each name their own Owner.
    virtual FName GetOwner() const = 0;
    virtual TArray<FFFXSettingDefinition> GetSettings() const = 0;
    virtual bool Has(FName Key) const = 0;
    virtual FFFXSettingValue GetValue(FName Key) const = 0;

    // Bot: Only with a value the setting accepts; the registry checks first. Takes effect on Apply.
    virtual void SetValue(FName Key, const FFFXSettingValue& Value) = 0;

    // Bot: Saves and applies every value set since the last Apply, at once.
    virtual void Apply() = 0;
};
