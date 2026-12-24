#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Settings/FFXSettingDefinition.h"
#include "Settings/FFXSettingSource.h"
#include "FFXSettingsSubsystem.generated.h"

class FFXRegisteredSettings;
class UFFXSettingEntry;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXSettingChanged, FName, Key);

// Bot: Every setting a player can change, from every owner, Core first. A setting says what its value is; whichever menu
// holds the menu slot decides how to draw it. Core's settings live in UE5's game user settings; a mod's either in a
// source of its own or, registered one at a time, in GameUserSettings.ini. Key bindings are every owner's Enhanced Input
// player-mappable keys, saved by Enhanced Input, and FFX's own, saved with Core's. Blueprint API: append only, never rename.
UCLASS()
class FFXBRIDGE_API UFFXSettingsSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    static const FName CoreOwner;

    UFUNCTION(BlueprintPure, Category = "FFX|Settings", meta = (WorldContext = "WorldContextObject"))
    static UFFXSettingsSubsystem* Get(const UObject* WorldContextObject);

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    void AddSource(const TSharedRef<IFFXSettingSource>& Source);

    // Bot: Starts the setting at its saved value, or its default when none is saved.
    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool RegisterSetting(FName Owner, const FFFXSettingDefinition& Definition);

    // Bot: Core first, then mods by load order, then any other owner by name.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    TArray<FName> GetOwners() const;

    // Bot: By Order, then as added. Worked out on each call, and options can follow a value, so a menu asks again after applying.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    TArray<FFFXSettingDefinition> GetSettingsOf(FName Owner) const;

    // Bot: The same settings as objects, for a List View.
    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    TArray<UFFXSettingEntry*> GetEntriesOf(FName Owner);

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    bool FindSetting(FName Key, FFFXSettingDefinition& Definition) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FFFXSettingValue GetValue(FName Key) const;

    // Bot: Whether its AvailableWhen holds now; never for a derived setting, which can't be set or reset either.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    bool IsAvailable(FName Key) const;

    // Bot: Refuses them all if any setting doesn't accept its value. Each source saves and applies its share at once, then
    // OnSettingChanged broadcasts for each.
    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool SetValues(const TMap<FName, FFFXSettingValue>& Values);

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool SetValue(FName Key, const FFFXSettingValue& Value) { return SetValues({ { Key, Value } }); }

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool ResetToDefault(FName Key);

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    bool GetBool(FName Key) const { return GetValue(Key).Bool; }

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    double GetNumber(FName Key) const { return GetValue(Key).Number; }

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    FName GetChoice(FName Key) const { return GetValue(Key).Choice; }

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool SetBool(FName Key, bool Value) { return SetValue(Key, FFFXSettingValue::OfBool(Value)); }

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool SetNumber(FName Key, double Value) { return SetValue(Key, FFFXSettingValue::OfNumber(Value)); }

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    bool SetChoice(FName Key, FName Value) { return SetValue(Key, FFFXSettingValue::OfChoice(Value)); }

    UPROPERTY(BlueprintAssignable, Category = "FFX|Settings")
    FFFXSettingChanged OnSettingChanged;

private:
    static FName OwnerOf(const IFFXSettingSource& Source, const FFFXSettingDefinition& Definition);
    TSharedPtr<IFFXSettingSource> SourceOf(FName Key) const;
    bool IsValidDefinition(const FFFXSettingDefinition& Definition) const;

    TArray<TSharedRef<IFFXSettingSource>> Sources;
    TMap<FName, TSharedRef<FFXRegisteredSettings>> Registered;
};
