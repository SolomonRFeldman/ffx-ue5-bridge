#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Settings/FFXSettingDefinition.h"
#include "FFXSettingEntry.generated.h"

class UFFXSettingsSubsystem;

// Bot: One setting as an object, the item a menu's List View takes: its definition, value and availability, read live
// from the registry, and the ways to change it. Only GetEntriesOf makes them. Blueprint API: append only, never rename.
UCLASS(BlueprintType, meta = (DontUseGenericSpawnObject = "true"))
class FFXBRIDGE_API UFFXSettingEntry : public UObject
{
    GENERATED_BODY()

public:
    static UFFXSettingEntry* Make(UFFXSettingsSubsystem& Registry, FName Key);

    // Bot: Applied is the value the registry holds; an unchoosable option is stepped to only while it is that value, which
    // undoes the change.
    static FFFXSettingValue Stepped(const FFFXSettingDefinition& Definition, const FFFXSettingValue& From, const FFFXSettingValue& Applied, int32 Direction);

    static bool SameValue(const FFFXSettingDefinition& Definition, const FFFXSettingValue& A, const FFFXSettingValue& B);

    static FText ValueText(const FFFXSettingDefinition& Definition, const FFFXSettingValue& Value);

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FName GetKey() const { return Key; }

    // Bot: Worked out on each call, since options can follow a value.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FFFXSettingDefinition GetDefinition() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FFFXSettingValue GetValue() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    bool IsAvailable() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FText GetValueText() const { return TextOf(GetValue()); }

    // Bot: For a menu that holds changes until it applies them.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FText TextOf(const FFFXSettingValue& Value) const;

    // Bot: The value one step on from From: a bool flips, a number moves by its Step, a choice moves to the next choosable
    // option; a key doesn't step.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FFFXSettingValue GetStepped(const FFFXSettingValue& From, int32 Direction) const;

    // Bot: Refused while the setting is unavailable.
    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool SetValue(const FFFXSettingValue& Value);

    // Bot: Applies the value one step on at once; false when there is no step that way.
    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool Step(int32 Direction);

private:
    UFFXSettingsSubsystem& Registry() const;

    FName Key;
};
