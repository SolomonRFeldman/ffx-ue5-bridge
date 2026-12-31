#include "GameState/FFXTableReader.h"

#include "Channels/FFXChannelSubsystem.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXTableReader)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXTableRecords)

bool UFFXTableReader::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXTableReader::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Commands.Open(TEXT("commands"), Channels.ReceiveState<FFFXCommandTable>(TEXT("ffx.tables.commands")), *this, Kept);
    Items.Open(TEXT("items"), Channels.ReceiveState<FFFXItemTable>(TEXT("ffx.tables.items")), *this, Kept);
    KeyItems.Open(TEXT("key items"), Channels.ReceiveState<FFFXKeyItemTable>(TEXT("ffx.tables.key-items")), *this, Kept);
    GearAbilities.Open(TEXT("gear abilities"), Channels.ReceiveState<FFFXGearAbilityTable>(TEXT("ffx.tables.gear-abilities")), *this, Kept);
    Monsters.Open(TEXT("monsters"), Channels.ReceiveState<FFFXMonsterTable>(TEXT("ffx.tables.monsters")), *this, Kept);
    Characters.Open(TEXT("characters"), Channels.ReceiveState<FFFXCharacterTable>(TEXT("ffx.tables.characters")));
}
