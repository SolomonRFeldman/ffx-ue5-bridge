#include "Audio/FFXAudioLevelsSubsystem.h"

#include "AudioDevice.h"
#include "Engine/World.h"
#include "Settings/FFXAudioSettings.h"
#include "Settings/FFXGameUserSettings.h"
#include "Settings/FFXSettingsSubsystem.h"

namespace
{
    // Bot: Mirrored by the mod's AudioLevelsChannel.cs.
    constexpr TCHAR AudioLevelsMemoryName[] = TEXT("FFX_UE5_AudioLevels");
    constexpr int32 AudioLevelsMemorySize = 16;
    constexpr int32 LevelsVersionOffset = 0;
    constexpr int32 LevelsMusicOffset = 4;
    constexpr int32 LevelsVoiceOffset = 8;
    constexpr int32 LevelsSfxOffset = 12;
}

void UFFXAudioLevelsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (!Channel.Open(AudioLevelsMemoryName, AudioLevelsMemorySize, true))
    {
        UE_LOG(LogTemp, Error, TEXT("FFXBridge: couldn't open the audio levels channel; FFX keeps its own Music, Voice and SFX levels."));
    }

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

    Channel.WriteUInt32(LevelsMusicOffset, UserSettings->GetVolume(EFFXVolume::Music));
    Channel.WriteUInt32(LevelsVoiceOffset, UserSettings->GetVolume(EFFXVolume::Voice));
    Channel.WriteUInt32(LevelsSfxOffset, UserSettings->GetVolume(EFFXVolume::Sfx));
    FPlatformMisc::MemoryBarrier();
    // Bot: Bumped from what the section holds, so a new UE5 session never repeats a version the mod already applied.
    Channel.WriteUInt32(LevelsVersionOffset, FMath::Max(Channel.ReadUInt32(LevelsVersionOffset) + 1, 1u));
}

bool UFFXAudioLevelsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}
