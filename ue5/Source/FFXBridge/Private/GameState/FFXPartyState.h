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

    // Bot: One of FFX's own characters. Before play began, no one.
    const FFFXMemberRecord& Of(int32 CharacterId) const;
    const FFFXLearnedRecord& LearnedBy(int32 CharacterId) const;

    // Bot: A subsystem the collection keeps for as long as the party's.
    const UFFXTableReader& Tables;

    TFFXStateView<FFFXPartyRecord, FFFXPartyRecord> Party;
    TFFXStateView<FFFXAbilitiesRecord, FFFXAbilitiesRecord> Abilities;
};
