#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXPartyRecords.h"
#include "GameState/FFXStateView.h"

class UFFXChannelSubsystem;
class UFFXTableReader;

// Bot: What FFX says of the party now, which the party subsystem and its members answer from.
class FFFXPartyState
{
public:
    FFFXPartyState(UFFXChannelSubsystem& Channels, const UFFXTableReader& InTables);

    // Bot: Anyone who can be a member. Before play began, no one.
    const FFFXMemberRecord& Of(int32 CharacterId) const;
    const FFFXLearnedRecord& LearnedBy(int32 CharacterId) const;
    // Bot: The id of the one who has this model, or INDEX_NONE.
    int32 WhoHasModel(uint16 ModelId) const;

    // Bot: A subsystem the collection keeps for as long as the party's.
    const UFFXTableReader& Tables;

    TFFXStateView<FFFXPartyRecord, FFFXPartyRecord> Party;
    TFFXStateView<FFFXAbilitiesRecord, FFFXAbilitiesRecord> Abilities;

private:
    TFFXStateView<FFFXModelsRecord, TMap<int32, int32>> CharacterOfModel;
};
