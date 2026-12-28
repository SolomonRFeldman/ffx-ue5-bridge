#include "GameState/FFXPartyState.h"

#include "Channels/FFXChannelSubsystem.h"
#include "GameState/FFXTableReader.h"

namespace
{
    template <typename TRecord>
    const TRecord& Find(const TArray<TRecord>& Characters, int32 CharacterId)
    {
        static const TRecord Nobody;
        return Characters.IsValidIndex(CharacterId) ? Characters[CharacterId] : Nobody;
    }
}

FFFXPartyState::FFFXPartyState(UFFXChannelSubsystem& Channels, const UFFXTableReader& InTables) : Tables(InTables)
{
    Party.Open(TEXT("party"), Channels.ReceiveState<FFFXPartyRecord>(TEXT("ffx.party")), [](const FFFXPartyRecord& Sent) { return Sent; });
    Abilities.Open(TEXT("abilities"), Channels.ReceiveState<FFFXAbilitiesRecord>(TEXT("ffx.party.abilities")), [](const FFFXAbilitiesRecord& Sent) { return Sent; });
}

const FFFXMemberRecord& FFFXPartyState::Of(int32 CharacterId) const { return Find(Party.Get().Characters, CharacterId); }
const FFFXLearnedRecord& FFFXPartyState::LearnedBy(int32 CharacterId) const { return Find(Abilities.Get().Characters, CharacterId); }
