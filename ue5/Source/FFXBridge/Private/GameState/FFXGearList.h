#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXInventoryRecords.h"
#include "GameState/FFXStateView.h"
#include "UObject/Object.h"
#include "FFXGearList.generated.h"

class UFFXChannelSubsystem;
class UFFXGear;
class UFFXSessionSubsystem;

// Bot: Keeps one object for each piece of the party's gear, from when they get it until they lose it or another game starts.
UCLASS()
class UFFXGearList : public UObject
{
    GENERATED_BODY()

public:
    void Open(UFFXChannelSubsystem& Channels, const UFFXSessionSubsystem& InSession);

    // Bot: Brings the pieces up to date with what FFX last sent. A piece does it before each answer, as handlers may ask one before
    // the inventory raises its events.
    void Refresh();

    // Bot: As FFX lists them, one for each of the record's pieces.
    const TArray<TObjectPtr<UFFXGear>>& Get();
    const FFFXGearRecord& GetRecord() const;
    uint32 GetRevision() const;

private:
    void Follow(bool bSameGame);

    UPROPERTY()
    TArray<TObjectPtr<UFFXGear>> Pieces;

    UPROPERTY()
    TObjectPtr<const UFFXSessionSubsystem> Session;

    TFFXStateView<FFFXGearRecord, FFFXGearRecord> Now;
    FFFXGearRecord Followed;
    uint32 FollowedRevision = 0;
    uint32 GamesStarted = 0;
};
