#include "GameState/FFXGearList.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXGear.h"
#include "GameState/FFXSessionSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXGearList)

void UFFXGearList::Open(UFFXChannelSubsystem& Channels, const UFFXSessionSubsystem& InSession)
{
    Session = &InSession;
    Now.Open(TEXT("gear"), Channels.ReceiveState<FFFXGearRecord>(TEXT("ffx.inventory.gear")), [](const FFFXGearRecord& Sent) { return Sent; });
}

const FFFXGearRecord& UFFXGearList::GetRecord() const { return Now.Get(); }
uint32 UFFXGearList::GetRevision() const { return Now.GetRevision(); }

const TArray<TObjectPtr<UFFXGear>>& UFFXGearList::Get()
{
    Refresh();
    return Pieces;
}

void UFFXGearList::Refresh()
{
    // Bot: A save's gear comes in while the game still starts, so the pieces are made anew then and as it has started.
    const bool bStarted = GamesStarted != Session->GetGamesStarted();
    GamesStarted = Session->GetGamesStarted();
    if (bStarted || FollowedRevision != Now.GetRevision()) Follow(!bStarted && !Session->IsGameStarting() && Session->IsInPlay());
}

void UFFXGearList::Follow(bool bSameGame)
{
    const FFFXGearRecord Before = MoveTemp(Followed);
    const TArray<TObjectPtr<UFFXGear>> Had = MoveTemp(Pieces);
    Followed = Now.Get();
    FollowedRevision = Now.GetRevision();

    Pieces.Reset();
    for (const FFFXGearPieceRecord& Piece : Followed.Pieces)
    {
        const int32 Kept = bSameGame ? Before.Pieces.IndexOfByPredicate([&Piece](const FFFXGearPieceRecord& Old) { return Old.Slot == Piece.Slot && Old.IsSamePiece(Piece); }) : INDEX_NONE;
        if (Kept != INDEX_NONE) Had[Kept]->Follow(Piece);
        Pieces.Add(Kept != INDEX_NONE ? Had[Kept].Get() : UFFXGear::Make(*this, Piece));
    }
    for (UFFXGear* Piece : Had)
    {
        if (!Pieces.Contains(Piece)) Piece->Lose();
    }
}
