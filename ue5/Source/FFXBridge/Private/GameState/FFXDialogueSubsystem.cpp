#include "GameState/FFXDialogueSubsystem.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXDialogueRecords.h"
#include "GameState/FFXStateText.h"
#include "GameState/FFXStateView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXDialogueSubsystem)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXDialogueTypes)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXDialogueRecords)

class FFFXDialogueViews
{
public:
    explicit FFFXDialogueViews(UFFXChannelSubsystem& Channels)
    {
        Dialogue.Open(TEXT("dialogue"), Channels.ReceiveState<FFFXDialogueRecord>(TEXT("ffx.dialogue")), [](const FFFXDialogueRecord& Sent) { return Sent; });
        Voice.Open(TEXT("voice"), Channels.ReceiveState<FFFXVoiceRecord>(TEXT("ffx.dialogue.voice")), [](const FFFXVoiceRecord& Sent) { return Sent; });
    }

    TFFXStateView<FFFXDialogueRecord, FFFXDialogueRecord> Dialogue;
    TFFXStateView<FFFXVoiceRecord, FFFXVoiceRecord> Voice;
};

namespace
{
    bool HasLine(const TArray<FFFXDialogueLine>& Lines, int32 Number)
    {
        return Lines.ContainsByPredicate([Number](const FFFXDialogueLine& Line) { return Line.Number == Number; });
    }
}

void UFFXDialogueSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Views = MakePimpl<FFFXDialogueViews>(*Collection.InitializeDependency<UFFXChannelSubsystem>());
}

const TArray<FFFXDialogueLine>& UFFXDialogueSubsystem::GetLines() const { return Views->Dialogue.Get().Lines; }

bool UFFXDialogueSubsystem::GetChoice(FFFXDialogueChoice& Choice) const
{
    const FFFXDialogueChoice& Offered = Views->Dialogue.Get().Choice;
    if (Offered.Number == 0) return false;
    Choice = Offered;
    return true;
}

bool UFFXDialogueSubsystem::GetVoice(FFFXVoice& Voice) const
{
    const FFFXVoiceRecord& Record = Views->Voice.Get();
    if (!Record.bPlaying) return false;
    Voice = { Record.Id, Record.Name };
    return true;
}

void UFFXDialogueSubsystem::RaiseEvents()
{
    // Bot: Copies, as a handler may ask for the state anew.
    const FFFXDialogueRecord Dialogue = Views->Dialogue.Get();
    const FFFXVoiceRecord Voice = Views->Voice.Get();
    const FTold Before = Told ? MoveTemp(*Told) : FTold{ {}, 0, Dialogue.Made.Number, Voice.bPlaying ? 0 : Voice.Number };
    Told = FTold{ Dialogue.Lines, Dialogue.Choice.Number, Dialogue.Made.Number, Voice.Number };

    if (Dialogue.Made.Number != 0 && Dialogue.Made.Number != Before.MadeNumber) OnChoiceMade.Broadcast(Dialogue.Made);
    for (const FFFXDialogueLine& Line : Before.Lines)
    {
        if (!HasLine(Dialogue.Lines, Line.Number)) OnLineClosed.Broadcast(Line);
    }
    for (const FFFXDialogueLine& Line : Dialogue.Lines)
    {
        if (!HasLine(Before.Lines, Line.Number)) OnLineShown.Broadcast(Line);
    }
    if (Dialogue.Choice.Number != 0 && Dialogue.Choice.Number != Before.ChoiceNumber) OnChoiceOffered.Broadcast(Dialogue.Choice);
    if (Voice.Number != 0 && Voice.Number != Before.VoiceNumber) OnVoiceStarted.Broadcast({ Voice.Id, Voice.Name });
}

FString UFFXDialogueSubsystem::Describe() const
{
    TArray<FString> Lines;
    for (const FFFXDialogueLine& Line : GetLines()) Lines.Add(TEXT("line ") + FFXStateText::Of(Line));
    if (FFFXDialogueChoice Choice; GetChoice(Choice)) Lines.Add(TEXT("choice ") + FFXStateText::Of(Choice));
    if (FFFXVoice Voice; GetVoice(Voice)) Lines.Add(TEXT("voice ") + FFXStateText::Of(Voice));
    return Lines.IsEmpty() ? TEXT("nothing is said") : FString::Join(Lines, TEXT("\n"));
}
