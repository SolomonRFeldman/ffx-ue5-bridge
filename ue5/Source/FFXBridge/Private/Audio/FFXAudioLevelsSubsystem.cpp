#include "Audio/FFXAudioLevelsSubsystem.h"

#include "AudioDevice.h"
#include "Channels/FFXChannelSubsystem.h"
#include "Engine/World.h"
#include "Settings/FFXAudioSettings.h"
#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

void UFFXAudioLevelsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (UFFXSettingsSubsystem* Settings = UFFXSettingsSubsystem::Get(&InWorld))
    {
        Settings->OnSettingChanged.AddUniqueDynamic(this, &UFFXAudioLevelsSubsystem::HandleSettingChanged);
    }
    Apply();
}

void UFFXAudioLevelsSubsystem::HandleSettingChanged(FName Key)
{
    if (FFXAudioSettings::IsVolumeKey(Key)) Apply();
}

void UFFXAudioLevelsSubsystem::Apply()
{
    const UFFXGameUserSettings* UserSettings = UFFXGameUserSettings::GetFFXGameUserSettings();
    if (!UserSettings) return;

    if (FAudioDevice* AudioDevice = GetWorld()->GetAudioDeviceRaw())
    {
        AudioDevice->SetTransientPrimaryVolume(UserSettings->GetVolume(EFFXVolume::Master) / static_cast<float>(UFFXGameUserSettings::FullVolume));
    }

    FFFXAudioLevels Levels;
    Levels.Music = UserSettings->GetVolume(EFFXVolume::Music);
    Levels.Voice = UserSettings->GetVolume(EFFXVolume::Voice);
    Levels.Sfx = UserSettings->GetVolume(EFFXVolume::Sfx);
    GetWorld()->GetSubsystem<UFFXChannelSubsystem>()->SetState(TEXT("ffx.audio-levels"), Levels);
}

bool UFFXAudioLevelsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
