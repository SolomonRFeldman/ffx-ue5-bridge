#include "GameState/FFXConfigSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXSessionSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXConfigSubsystem)

namespace
{
    constexpr TPair<EFFXConfigSetting, bool FFFXConfigRecord::*> ConfigSettings[] =
    {
        { EFFXConfigSetting::OriginalSoundtrack, &FFFXConfigRecord::bOriginalSoundtrack },
        { EFFXConfigSetting::Subtitles,          &FFFXConfigRecord::bSubtitles },
        { EFFXConfigSetting::SpeakerNames,       &FFFXConfigRecord::bSpeakerNames },
        { EFFXConfigSetting::CursorMemory,       &FFFXConfigRecord::bCursorMemory },
        { EFFXConfigSetting::Help,               &FFFXConfigRecord::bHelp },
        { EFFXConfigSetting::ShortSummons,       &FFFXConfigRecord::bShortSummons },
        { EFFXConfigSetting::Map,                &FFFXConfigRecord::bMap },
        { EFFXConfigSetting::Vibration,          &FFFXConfigRecord::bVibration },
    };
}

void UFFXConfigSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Record = MakePimpl<TFFXStateView<FFFXConfigRecord, FFFXConfigRecord>>();
    Record->Open(TEXT("config"), Channels.ReceiveState<FFFXConfigRecord>(TEXT("ffx.config")), [](const FFFXConfigRecord& Sent) { return Sent; });
    Changes = Channels.SendEvents<FFFXConfigChange>(TEXT("ffx.config.change"));
}

EFFXLanguage UFFXConfigSubsystem::GetLanguage() const { return Record->Get().Language; }
bool UFFXConfigSubsystem::IsOriginalSoundtrackOn() const { return Record->Get().bOriginalSoundtrack; }
bool UFFXConfigSubsystem::AreSubtitlesOn() const { return Record->Get().bSubtitles; }
bool UFFXConfigSubsystem::AreSpeakerNamesOn() const { return Record->Get().bSpeakerNames; }
bool UFFXConfigSubsystem::IsCursorMemoryOn() const { return Record->Get().bCursorMemory; }
bool UFFXConfigSubsystem::IsHelpOn() const { return Record->Get().bHelp; }
bool UFFXConfigSubsystem::AreShortSummonsOn() const { return Record->Get().bShortSummons; }
bool UFFXConfigSubsystem::IsMapOn() const { return Record->Get().bMap; }
bool UFFXConfigSubsystem::IsVibrationOn() const { return Record->Get().bVibration; }

void UFFXConfigSubsystem::SetOriginalSoundtrackOn(bool bOn) { Change(EFFXConfigSetting::OriginalSoundtrack, bOn); }
void UFFXConfigSubsystem::SetSubtitlesOn(bool bOn) { Change(EFFXConfigSetting::Subtitles, bOn); }
void UFFXConfigSubsystem::SetSpeakerNamesOn(bool bOn) { Change(EFFXConfigSetting::SpeakerNames, bOn); }
void UFFXConfigSubsystem::SetCursorMemoryOn(bool bOn) { Change(EFFXConfigSetting::CursorMemory, bOn); }
void UFFXConfigSubsystem::SetHelpOn(bool bOn) { Change(EFFXConfigSetting::Help, bOn); }
void UFFXConfigSubsystem::SetShortSummonsOn(bool bOn) { Change(EFFXConfigSetting::ShortSummons, bOn); }
void UFFXConfigSubsystem::SetMapOn(bool bOn) { Change(EFFXConfigSetting::Map, bOn); }
void UFFXConfigSubsystem::SetVibrationOn(bool bOn) { Change(EFFXConfigSetting::Vibration, bOn); }

void UFFXConfigSubsystem::Change(EFFXConfigSetting Setting, bool bOn)
{
    Changes.Send({ Setting, bOn });
}

void UFFXConfigSubsystem::RaiseEvents()
{
    const FFFXConfigRecord Before = Told;
    const FFFXConfigRecord Now = Record->Get();
    const uint32 GamesStartedBefore = ToldGamesStarted;
    Told = Now;
    ToldGamesStarted = Session->GetGamesStarted();

    // Bot: A game that starts is the session's to tell of, alone. FFX clears the save before one is in play.
    if (ToldGamesStarted != GamesStartedBefore || Session->IsGameStarting() || !Session->IsInPlay()) return;

    for (const auto& [Setting, bIsOn] : ConfigSettings)
    {
        if (Now.*bIsOn != Before.*bIsOn) OnSettingChanged.Broadcast(Setting);
    }
}

FString UFFXConfigSubsystem::Describe() const
{
    return FFXStateText::Of(Record->Get());
}
