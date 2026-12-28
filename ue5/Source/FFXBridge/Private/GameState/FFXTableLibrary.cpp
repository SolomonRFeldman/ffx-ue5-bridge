#include "GameState/FFXTableLibrary.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXTableReader.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXTableLibrary)
#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXTableTypes)

namespace
{
    // Bot: Null in a world no game plays in.
    const UFFXTableReader* ReaderOf(const UObject* WorldContextObject)
    {
        const UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
        return World ? World->GetSubsystem<UFFXTableReader>() : nullptr;
    }

    template <typename TRow, typename TRecord>
    bool TryFind(const TFFXTable<TRow, TRecord>& Table, int32 Id, TRow& Out)
    {
        const TRow* Row = Table.Find(Id);
        if (Row) Out = *Row;
        return Row != nullptr;
    }
}

bool UFFXTableLibrary::GetFFXCommand(const UObject* WorldContextObject, int32 Id, FFFXCommand& Command)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader && TryFind(Reader->Commands, Id, Command);
}

TArray<FFFXCommand> UFFXTableLibrary::GetAllFFXCommands(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Commands.GetAll() : TArray<FFFXCommand>();
}

bool UFFXTableLibrary::GetFFXItem(const UObject* WorldContextObject, int32 Id, FFFXItem& Item)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader && TryFind(Reader->Items, Id, Item);
}

TArray<FFFXItem> UFFXTableLibrary::GetAllFFXItems(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Items.GetAll() : TArray<FFFXItem>();
}

bool UFFXTableLibrary::GetFFXKeyItem(const UObject* WorldContextObject, int32 Id, FFFXKeyItem& KeyItem)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader && TryFind(Reader->KeyItems, Id, KeyItem);
}

TArray<FFFXKeyItem> UFFXTableLibrary::GetAllFFXKeyItems(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->KeyItems.GetAll() : TArray<FFFXKeyItem>();
}

bool UFFXTableLibrary::GetFFXGearAbility(const UObject* WorldContextObject, int32 Id, FFFXGearAbility& GearAbility)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader && TryFind(Reader->GearAbilities, Id, GearAbility);
}

TArray<FFFXGearAbility> UFFXTableLibrary::GetAllFFXGearAbilities(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->GearAbilities.GetAll() : TArray<FFFXGearAbility>();
}

bool UFFXTableLibrary::GetFFXMonster(const UObject* WorldContextObject, int32 Id, FFFXMonster& Monster)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader && TryFind(Reader->Monsters, Id, Monster);
}

TArray<FFFXMonster> UFFXTableLibrary::GetAllFFXMonsters(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Monsters.GetAll() : TArray<FFFXMonster>();
}

bool UFFXTableLibrary::GetFFXCharacter(const UObject* WorldContextObject, int32 Id, FFFXCharacter& Character)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader && TryFind(Reader->Characters, Id, Character);
}

TArray<FFFXCharacter> UFFXTableLibrary::GetAllFFXCharacters(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Characters.GetAll() : TArray<FFFXCharacter>();
}
