#include "GameState/FFXSoundSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXSameGame.h"
#include "GameState/FFXSoundRecords.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSoundRecords)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSoundSubsystem)

namespace
{
    constexpr float FullVolume = 127.0f;
    constexpr float MiddlePan = 63.0f;

    FFFXSoundEffect Describe(const FFFXSoundEffectStarted& Started)
    {
        return { Started.Id, Started.Volume / FullVolume, FMath::Clamp((Started.Pan - MiddlePan) / MiddlePan, -1.0f, 1.0f) };
    }
}

class FFFXSoundState
{
public:
    FFFXSoundState(UFFXChannelSubsystem& Channels, const UFFXSessionSubsystem& InSession) : Session(InSession)
    {
        Music.Open(TEXT("music"), Channels.ReceiveState<FFFXMusicRecord>(TEXT("ffx.sound.music")), [](const FFFXMusicRecord& Sent) { return Sent; });
        Effects = Channels.ReceiveEvents<FFFXSoundEffectStarted>(TEXT("ffx.sound.effects"));
    }

    const UFFXSessionSubsystem& Session;
    TFFXStateView<FFFXMusicRecord, FFFXMusicRecord> Music;
    TFFXEventReceiver<FFFXSoundEffectStarted> Effects;
    TArray<FFFXSoundEffectStarted> EffectsToTell;

    // Bot: What the events have told of.
    FFFXSameGame SameGame;
    int32 ToldTrack = INDEX_NONE;
};

void UFFXSoundSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    State = MakePimpl<FFFXSoundState>(*Collection.InitializeDependency<UFFXChannelSubsystem>(), *Collection.InitializeDependency<UFFXSessionSubsystem>());
    State->Effects.Received(this, [this](const FFFXSoundEffectStarted& Started) { State->EffectsToTell.Add(Started); });
}

bool UFFXSoundSubsystem::GetMusicTrack(int32& Track) const
{
    Track = State->Music.Get().Track;
    return Track != INDEX_NONE;
}

void UFFXSoundSubsystem::RaiseEvents()
{
    RaiseMusic(State->SameGame.Follow(State->Session));

    const TArray<FFFXSoundEffectStarted> ToTell = MoveTemp(State->EffectsToTell);
    State->EffectsToTell.Reset();
    for (const FFFXSoundEffectStarted& Started : ToTell) OnSoundEffectStarted.Broadcast(::Describe(Started));
}

void UFFXSoundSubsystem::RaiseMusic(bool bSameGame)
{
    const int32 Before = State->ToldTrack;
    const int32 Now = State->Music.Get().Track;
    State->ToldTrack = Now;

    // Bot: A game that starts is the session's to tell of, alone.
    if (Before == Now || !bSameGame) return;
    if (Before != INDEX_NONE) OnMusicStopped.Broadcast(Before);
    if (Now != INDEX_NONE) OnMusicStarted.Broadcast(Now);
}

FString UFFXSoundSubsystem::Describe() const
{
    return FFXStateText::Of(State->Music.Get());
}
