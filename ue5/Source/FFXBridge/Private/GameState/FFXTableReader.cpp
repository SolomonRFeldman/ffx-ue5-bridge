#include "GameState/FFXTableReader.h"

#include "Channels/FFXChannelSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXTableReader)

bool UFFXTableReader::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXTableReader::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Commands.Open(TEXT("commands"), Channels.ReceiveState<FFFXCommandTable>(TEXT("ffx.tables.commands")));
    Items.Open(TEXT("items"), Channels.ReceiveState<FFFXItemTable>(TEXT("ffx.tables.items")));
    GearAbilities.Open(TEXT("gear abilities"), Channels.ReceiveState<FFFXGearAbilityTable>(TEXT("ffx.tables.gear-abilities")));
    Monsters.Open(TEXT("monsters"), Channels.ReceiveState<FFFXMonsterTable>(TEXT("ffx.tables.monsters")));
    Characters.Open(TEXT("characters"), Channels.ReceiveState<FFFXCharacterTable>(TEXT("ffx.tables.characters")));
    SphereNodeKinds.Open(TEXT("sphere node kinds"), Channels.ReceiveState<FFFXSphereNodeKindTable>(TEXT("ffx.tables.sphere-node-kinds")));
}
