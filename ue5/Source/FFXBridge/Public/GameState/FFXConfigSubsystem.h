#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "Templates/PimplPtr.h"
#include "FFXConfigSubsystem.generated.h"

template <typename TRecord, typename TValue> class TFFXStateView;
class UFFXSessionSubsystem;

// The languages FFX comes in, with its own numbers for them.
UENUM(BlueprintType)
enum class EFFXLanguage : uint8
{
    Japanese = 0,
    English  = 1,
    French   = 2,
    Spanish  = 3,
    German   = 4,
    Italian  = 5,
    Korean   = 9,
    Chinese  = 10,
};

// The settings of FFX's Config menu, in its order.
UENUM(BlueprintType)
enum class EFFXConfigSetting : uint8
{
    OriginalSoundtrack,
    Subtitles,
    SpeakerNames,
    CursorMemory,
    Help,
    ShortSummons,
    Map,
    Vibration,
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXConfigSettingChanged, EFFXConfigSetting, Setting);

// Bot: The channel ffx.config, from the mod's ConfigRecord.cs.
USTRUCT()
struct FFFXConfigRecord
{
    GENERATED_BODY()

    UPROPERTY() EFFXLanguage Language = EFFXLanguage::English;
    UPROPERTY() bool bOriginalSoundtrack = false;
    UPROPERTY() bool bSubtitles = false;
    UPROPERTY() bool bSpeakerNames = false;
    UPROPERTY() bool bCursorMemory = false;
    UPROPERTY() bool bHelp = false;
    UPROPERTY() bool bShortSummons = false;
    UPROPERTY() bool bMap = false;
    UPROPERTY() bool bVibration = false;
};

// Bot: The channel ffx.config.change, which the mod's ConfigModule.cs follows.
USTRUCT()
struct FFFXConfigChange
{
    GENERATED_BODY()

    UPROPERTY() EFFXConfigSetting Setting = EFFXConfigSetting::OriginalSoundtrack;
    UPROPERTY() bool bOn = false;
};

// FFX's settings: those of its Config menu, which a save keeps, and the language it runs in. FFX makes a change in its next step,
// also while paused: OnSettingChanged tells once it has, and until then the old value is the answer.
UCLASS(MinimalAPI)
class UFFXConfigSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // The language of FFX's text. It is set as the game starts.
    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API EFFXLanguage GetLanguage() const;

    // Whether the music is the original soundtrack, not the arranged one.
    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool IsOriginalSoundtrackOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetOriginalSoundtrackOn(bool bOn);

    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool AreSubtitlesOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetSubtitlesOn(bool bOn);

    // Whether the subtitles say who is speaking.
    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool AreSpeakerNamesOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetSpeakerNamesOn(bool bOn);

    // Whether the battle menus open on the command chosen last.
    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool IsCursorMemoryOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetCursorMemoryOn(bool bOn);

    // Whether FFX shows its help messages.
    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool IsHelpOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetHelpOn(bool bOn);

    // Whether an aeon summoned before arrives with a short scene, not the full one.
    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool AreShortSummonsOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetShortSummonsOn(bool bOn);

    // Whether the map of the room is on screen.
    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool IsMapOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetMapOn(bool bOn);

    UFUNCTION(BlueprintPure, Category = "FFX|Config")
    FFXBRIDGE_API bool IsVibrationOn() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Config")
    FFXBRIDGE_API void SetVibrationOn(bool bOn);

    // A setting was changed, in either game. A game that starts or loads brings its own settings, which this doesn't tell of.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Config")
    FFFXConfigSettingChanged OnSettingChanged;

private:
    void Change(EFFXConfigSetting Setting, bool bOn);

    UPROPERTY() TObjectPtr<UFFXSessionSubsystem> Session;
    TPimplPtr<TFFXStateView<FFFXConfigRecord, FFFXConfigRecord>> Record;
    TFFXEventSender<FFFXConfigChange> Changes;
    FFFXConfigRecord Told;
    uint32 ToldGamesStarted = 0;
};
