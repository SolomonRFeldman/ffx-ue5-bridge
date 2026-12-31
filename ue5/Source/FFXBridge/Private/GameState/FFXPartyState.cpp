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

    TMap<int32, int32> ByModel(const FFFXModelsRecord& Sent)
    {
        TMap<int32, int32> Characters;
        for (const FFFXMemberModelsRecord& Character : Sent.Characters)
        {
            for (const int32 Model : Character.Models) Characters.Add(Model, Character.Id);
        }
        return Characters;
    }
}

FFFXPartyState::FFFXPartyState(UFFXChannelSubsystem& Channels, const UFFXTableReader& InTables) : Tables(InTables)
{
    Party.Open(TEXT("party"), Channels.ReceiveState<FFFXPartyRecord>(TEXT("ffx.party")), [](const FFFXPartyRecord& Sent) { return Sent; });
    Abilities.Open(TEXT("abilities"), Channels.ReceiveState<FFFXAbilitiesRecord>(TEXT("ffx.party.abilities")), [](const FFFXAbilitiesRecord& Sent) { return Sent; });
    CharacterOfModel.Open(TEXT("party's models"), Channels.ReceiveState<FFFXModelsRecord>(TEXT("ffx.party.models")), &ByModel);
}

const FFFXMemberRecord& FFFXPartyState::Of(int32 CharacterId) const { return Find(Party.Get().Characters, CharacterId); }
const FFFXLearnedRecord& FFFXPartyState::LearnedBy(int32 CharacterId) const { return Find(Abilities.Get().Characters, CharacterId); }

int32 FFFXPartyState::WhoHasModel(uint16 ModelId) const
{
    const int32* CharacterId = CharacterOfModel.Get().Find(ModelId);
    return CharacterId ? *CharacterId : INDEX_NONE;
}
