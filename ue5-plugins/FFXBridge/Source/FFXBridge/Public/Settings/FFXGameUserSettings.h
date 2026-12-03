#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "FFXGameUserSettings.generated.h"

UENUM(BlueprintType)
enum class EFFXUpscaler : uint8
{
    Tsr,
    Dlss,
};

// Bot: The usual presets, the same for TSR and DLSS; Native is DLAA under DLSS.
UENUM(BlueprintType)
enum class EFFXUpscalerQuality : uint8
{
    Native,
    Quality,
    Balanced,
    Performance,
    UltraPerformance,
};

// Bot: The levels on the Audio page, as percentages. Master scales everything UE5 plays; the rest are FFX's own.
UENUM(BlueprintType)
enum class EFFXVolume : uint8
{
    Master,
    Music,
    Voice,
    Sfx,
};

// Bot: UE5's game user settings plus the upscaler: the one store of Core's settings, saved in GameUserSettings.ini. The
// project names it in DefaultEngine.ini (GameUserSettingsClassName). Blueprint API: append only, never rename.
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class FFXBRIDGE_API UFFXGameUserSettings : public UGameUserSettings
{
    GENERATED_BODY()

public:
    static constexpr float DefaultFrameRateLimit = 60.0f;
    static constexpr EFFXUpscalerQuality DefaultUpscalerQuality = EFFXUpscalerQuality::Balanced;
    static constexpr int32 FullVolume = 100;

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    static UFFXGameUserSettings* GetFFXGameUserSettings();

    // Bot: False until UE5 has loaded the DLSS module, after its game instance starts.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    static bool IsDlssSupported();

    static float ScreenPercentageOf(EFFXUpscalerQuality Quality);

    // Bot: TSR where DLSS was chosen but the GPU can't run it.
    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    EFFXUpscaler GetUpscaler() const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    void SetUpscaler(EFFXUpscaler Value) { Upscaler = Value; }

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    EFFXUpscalerQuality GetUpscalerQuality() const { return UpscalerQuality; }

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    void SetUpscalerQuality(EFFXUpscalerQuality Value) { UpscalerQuality = Value; }

    UFUNCTION(BlueprintPure, Category = "FFX|Settings")
    int32 GetVolume(EFFXVolume Volume) const;

    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    void SetVolume(EFFXVolume Volume, int32 Percent);

    // Bot: In the editor the play window is the editor's, so only the rest applies there.
    UFUNCTION(BlueprintCallable, Category = "FFX|Settings")
    void ApplyAndSave();

    virtual int32 GetOverallScalabilityLevel() const override;
    virtual void SetToDefaults() override;
    virtual void ApplyNonResolutionSettings() override;

private:
    void ApplyUpscaler();
    int32& VolumeOf(EFFXVolume Volume);

    UPROPERTY(config)
    EFFXUpscaler Upscaler = EFFXUpscaler::Dlss;

    UPROPERTY(config)
    EFFXUpscalerQuality UpscalerQuality = DefaultUpscalerQuality;

    UPROPERTY(config)
    int32 MasterVolume = FullVolume;

    UPROPERTY(config)
    int32 MusicVolume = FullVolume;

    UPROPERTY(config)
    int32 VoiceVolume = FullVolume;

    UPROPERTY(config)
    int32 SfxVolume = FullVolume;

    FDelegateHandle UpscalerWaitHandle;
    bool bWarnedDlssUnsupported = false;
};
