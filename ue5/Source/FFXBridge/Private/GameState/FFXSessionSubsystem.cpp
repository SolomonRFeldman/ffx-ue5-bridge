#include "GameState/FFXSessionSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"
#include "Kismet/GameplayStatics.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXSessionSubsystem)

void UFFXSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Record = MakePimpl<TFFXStateView<FFFXSessionRecord, FFFXSessionRecord>>();
    Record->Open(TEXT("session"), Channels.ReceiveState<FFFXSessionRecord>(TEXT("ffx.session")), [](const FFFXSessionRecord& Sent) { return Sent; });
    NextRoom = Channels.ReceiveState<FFFXNextRoomRecord>(TEXT("ffx.room.next"));
    PauseRequest = Channels.SendState<FFFXPauseRequest>(TEXT("ffx.pause"));
}

bool UFFXSessionSubsystem::IsInPlay() const { return Record->Get().bInPlay; }
int32 UFFXSessionSubsystem::GetSaveSlot() const { return Record->Get().SaveSlot; }
FTimespan UFFXSessionSubsystem::GetPlayTime() const { return FTimespan::FromSeconds(Record->Get().PlayTimeSeconds); }
int64 UFFXSessionSubsystem::GetUpdateNumber() const { return UpdateNumber; }

bool UFFXSessionSubsystem::IsPaused() const
{
    return bPaused;
}

// Bot: UE5 pauses the standard way, and FFX as its own Esc menu does. FFXBridge ticks through the pause, so the frame gate and
// the mirror keep running.
void UFFXSessionSubsystem::SetPaused(bool bShouldPause)
{
    if (!PauseWorld(bShouldPause)) return;

    if (!bShouldPause && bFfxPaused) ++FfxPausesEnded;
    const bool bNewRequest = bPauseRequested != bShouldPause;
    bPauseRequested = bShouldPause;
    PauseRequest.Set({ bShouldPause, FfxPausesEnded });

    TellPaused(bShouldPause);
    if (bNewRequest && bPauseRequested == bShouldPause) OnPauseRequested.Broadcast(bShouldPause);
}

// Bot: Only as FFX's own pause begins or ends: after SetPaused(false), FFX's lasts until its next update, and the game is
// resumed already.
void UFFXSessionSubsystem::FollowFfxPause()
{
    const bool bFfxPausedNow = Record->Get().bPaused;
    if (bFfxPausedNow == bFfxPaused) return;

    bFfxPaused = bFfxPausedNow;
    if (!bPauseRequested && PauseWorld(bFfxPaused)) TellPaused(bFfxPaused);
}

bool UFFXSessionSubsystem::PauseWorld(bool bShouldPause)
{
    // Bot: SetGamePaused also says no when nothing is left to change.
    if (UGameplayStatics::IsGamePaused(this) == bShouldPause || UGameplayStatics::SetGamePaused(this, bShouldPause)) return true;

    UE_LOG(LogTemp, Warning, TEXT("FFXBridge: the game mode refused to %s the game."), bShouldPause ? TEXT("pause") : TEXT("resume"));
    return false;
}

void UFFXSessionSubsystem::TellPaused(bool bNowPaused)
{
    if (bPaused == bNowPaused) return;
    bPaused = bNowPaused;
    OnPausedChanged.Broadcast(bPaused);
}

void UFFXSessionSubsystem::ShowUpdate(uint32 Number)
{
    UpdateNumber = Number;
}

bool UFFXSessionSubsystem::IsGameStarting() const
{
    return Record->Get().Starting != EFFXGameStart::None;
}

uint32 UFFXSessionSubsystem::GetGamesStarted() const
{
    return Record->Get().LoadCount + Record->Get().NewGameCount;
}

void UFFXSessionSubsystem::RaiseEvents()
{
    FollowFfxPause();

    const FFFXSessionRecord Before = Told;
    const FFFXSessionRecord Now = Record->Get();
    Told = Now;
    if (Now.LoadCount != Before.LoadCount) OnGameLoaded.Broadcast(Now.SaveSlot);
    if (Now.NewGameCount != Before.NewGameCount) OnNewGameStarted.Broadcast();
    if (Now.Starting != Before.Starting) RaiseStarting(Now.Starting);
    if (Now.SaveCount != Before.SaveCount) OnGameSaved.Broadcast(Now.LastSavedSlot);
}

void UFFXSessionSubsystem::RaiseStarting(EFFXGameStart Start)
{
    FFFXNextRoomRecord Next;
    NextRoom.TryGet(Next);
    if (Start == EFFXGameStart::Load) OnGameLoading.Broadcast(Next.Id, Next.LevelName);
    if (Start == EFFXGameStart::NewGame) OnNewGameStarting.Broadcast(Next.Id, Next.LevelName);
}

FString UFFXSessionSubsystem::Describe() const
{
    FFFXSessionRecord Now = Record->Get();
    Now.bPaused = bPaused;
    return FString::Printf(TEXT("%s\nupdate %u"), *FFXStateText::Of(Now), UpdateNumber);
}
