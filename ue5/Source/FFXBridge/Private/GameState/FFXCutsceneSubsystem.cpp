#include "GameState/FFXCutsceneSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXCutsceneSubsystem)

namespace
{
    FFFXMovie ToMovie(const FFFXMovieRecord& Record)
    {
        return { Record.Id, Record.Name, Record.Frame };
    }
}

void UFFXCutsceneSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Record = MakePimpl<TFFXStateView<FFFXMovieRecord, FFFXMovieRecord>>();
    Record->Open(TEXT("movie"), Channels.ReceiveState<FFFXMovieRecord>(TEXT("ffx.cutscene")), [](const FFFXMovieRecord& Sent) { return Sent; });
}

bool UFFXCutsceneSubsystem::GetMovie(FFFXMovie& Movie) const
{
    if (!Record->Get().bPlaying) return false;
    Movie = ToMovie(Record->Get());
    return true;
}

void UFFXCutsceneSubsystem::RaiseEvents()
{
    const FFFXMovieRecord Before = Told;
    const FFFXMovieRecord Now = Record->Get();
    Told = Now;

    const bool bAnother = Now.Number != Before.Number;
    if (Before.bPlaying && (bAnother || !Now.bPlaying)) OnMovieEnded.Broadcast(ToMovie(Before));
    if (Now.bPlaying && (bAnother || !Before.bPlaying)) OnMovieStarted.Broadcast(ToMovie(Now));
}

FString UFFXCutsceneSubsystem::Describe() const
{
    FFFXMovie Movie;
    return GetMovie(Movie) ? TEXT("movie ") + FFXStateText::Of(Movie) : TEXT("no movie plays");
}
