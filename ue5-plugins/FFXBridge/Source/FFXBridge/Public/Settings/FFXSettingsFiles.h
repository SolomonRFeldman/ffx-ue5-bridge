#pragma once

#include "CoreMinimal.h"
#include "Settings/FFXSettingDefinition.h"

class FJsonObject;

// Bot: The saved values, one JSON file per owner in Saved/FFXSettings. A file keeps the values of settings that aren't
// registered yet, so an owner registering late finds them.
class FFXSettingsFiles
{
public:
    TOptional<FFFXSettingValue> Read(const FFFXSettingDefinition& Definition);
    void Write(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Value);

    static FString PathOf(FName Owner);

private:
    TSharedRef<FJsonObject> FileOf(FName Owner);

    TMap<FName, TSharedRef<FJsonObject>> Files;
};
