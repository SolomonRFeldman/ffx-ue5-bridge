#include "Settings/FFXAudioSettings.h"

#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

#define LOCTEXT_NAMESPACE "FFXAudioSettings"

namespace
{
    const FName SoundPage(TEXT("sound"));
    const FName VolumeSection(TEXT("volume"));
    constexpr double VolumeStep = 5.0;

    struct FVolumeSetting
    {
        EFFXVolume Volume;
        FName Key;
        FText DisplayName;
    };

    const TArray<FVolumeSetting>& VolumeSettings()
    {
        static const TArray<FVolumeSetting> Settings =
        {
            { EFFXVolume::Master, TEXT("core.audio.master"), LOCTEXT("Master", "Master volume") },
            { EFFXVolume::Music, TEXT("core.audio.music"), LOCTEXT("Music", "Music") },
            { EFFXVolume::Voice, TEXT("core.audio.voice"), LOCTEXT("Voice", "Voices") },
            { EFFXVolume::Sfx, TEXT("core.audio.sfx"), LOCTEXT("Sfx", "Sound effects") },
        };
        return Settings;
    }

    EFFXVolume VolumeOfKey(FName Key)
    {
        return VolumeSettings().FindByPredicate([Key](const FVolumeSetting& Each) { return Each.Key == Key; })->Volume;
    }
}

bool FFXAudioSettings::IsVolumeKey(FName Key)
{
    return VolumeSettings().ContainsByPredicate([Key](const FVolumeSetting& Each) { return Each.Key == Key; });
}

FName FFXAudioSettings::GetOwner() const
{
    return UFFXSettingsSubsystem::CoreOwner;
}

TArray<FFFXSettingDefinition> FFXAudioSettings::GetSettings() const
{
    TArray<FFFXSettingDefinition> Settings;
    for (const FVolumeSetting& Each : VolumeSettings())
    {
        FFFXSettingDefinition& Setting = Settings.AddDefaulted_GetRef();
        Setting.Key = Each.Key;
        Setting.Page = SoundPage;
        Setting.Section = VolumeSection;
        Setting.Order = Settings.Num() - 1;
        Setting.DisplayName = Each.DisplayName;
        Setting.Kind = EFFXSettingKind::Number;
        Setting.Min = 0.0;
        Setting.Max = UFFXGameUserSettings::FullVolume;
        Setting.Step = VolumeStep;
        Setting.Default = FFFXSettingValue::OfNumber(UFFXGameUserSettings::FullVolume);
        Setting.WidgetHint = TEXT("Slider");
    }
    return Settings;
}

FFFXSettingValue FFXAudioSettings::GetValue(FName Key) const
{
    return FFFXSettingValue::OfNumber(UserSettings.GetVolume(VolumeOfKey(Key)));
}

void FFXAudioSettings::SetValue(FName Key, const FFFXSettingValue& Value)
{
    UserSettings.SetVolume(VolumeOfKey(Key), FMath::RoundToInt32(Value.Number));
}

void FFXAudioSettings::Apply()
{
    UserSettings.SaveSettings();
}

#undef LOCTEXT_NAMESPACE
