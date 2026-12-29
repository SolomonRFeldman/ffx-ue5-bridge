#include "GameState/FFXPlayerSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXActor.h"
#include "GameState/FFXActorSubsystem.h"
#include "GameState/FFXPlayerRecords.h"
#include "GameState/FFXSessionSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPlayerSubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXPlayerRecords)

void UFFXPlayerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Session = Collection.InitializeDependency<UFFXSessionSubsystem>();
    Actors = Collection.InitializeDependency<UFFXActorSubsystem>();
    Record = MakePimpl<TFFXStateView<FFFXPlayerRecord, FFFXPlayerRecord>>();
    Record->Open(TEXT("player"), Collection.InitializeDependency<UFFXChannelSubsystem>()->ReceiveState<FFFXPlayerRecord>(TEXT("ffx.player")),
                 [](const FFFXPlayerRecord& Sent) { return Sent; });
}

bool UFFXPlayerSubsystem::IsHeldByScript() const { return Record->Get().bHeldByScript; }
UFFXActor* UFFXPlayerSubsystem::GetActor() const { return Actors->GetActorInSlot(Record->Get().ActorSlot); }

void UFFXPlayerSubsystem::RaiseEvents()
{
    const FTold Before = Told;
    const uint32 GamesStarted = Session->GetGamesStarted();
    // Bot: A game that starts is the session's to tell of, alone.
    const bool bGameStarts = GamesStarted != Before.GamesStarted || Session->IsGameStarting();
    // Bot: Nothing holds the player in battle, but no script let go of them for it.
    const bool bHeldByScript = Record->Get().bInBattle ? Before.bHeldByScript : IsHeldByScript();
    Told = { bHeldByScript, GamesStarted };
    if (bGameStarts) return;

    if (Told.bHeldByScript != Before.bHeldByScript) (Told.bHeldByScript ? OnHeldByScript : OnReleasedByScript).Broadcast();
}

FString UFFXPlayerSubsystem::Describe() const
{
    TArray<FString> Lines = { FFXStateText::Of(Record->Get()) };
    if (const UFFXActor* Actor = GetActor()) Lines.Add(TEXT("model ") + Actor->GetModel());
    return FString::Join(Lines, TEXT("\n"));
}
