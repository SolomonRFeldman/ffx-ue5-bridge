#include "GameState/FFXTableLibrary.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameState/FFXCommand.h"
#include "GameState/FFXGearAbility.h"
#include "GameState/FFXItem.h"
#include "GameState/FFXKeyItem.h"
#include "GameState/FFXMonster.h"
#include "GameState/FFXTableReader.h"
#include "GameState/FFXTableTypes.h"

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
}

UFFXCommand* UFFXTableLibrary::GetFFXCommand(const UObject* WorldContextObject, int32 Id)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Commands.Find(Id) : nullptr;
}

TArray<UFFXCommand*> UFFXTableLibrary::GetAllFFXCommands(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Commands.GetAll() : TArray<UFFXCommand*>();
}

UFFXItem* UFFXTableLibrary::GetFFXItem(const UObject* WorldContextObject, int32 Id)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Items.Find(Id) : nullptr;
}

TArray<UFFXItem*> UFFXTableLibrary::GetAllFFXItems(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Items.GetAll() : TArray<UFFXItem*>();
}

UFFXKeyItem* UFFXTableLibrary::GetFFXKeyItem(const UObject* WorldContextObject, int32 Id)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->KeyItems.Find(Id) : nullptr;
}

TArray<UFFXKeyItem*> UFFXTableLibrary::GetAllFFXKeyItems(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->KeyItems.GetAll() : TArray<UFFXKeyItem*>();
}

UFFXGearAbility* UFFXTableLibrary::GetFFXGearAbility(const UObject* WorldContextObject, int32 Id)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->GearAbilities.Find(Id) : nullptr;
}

TArray<UFFXGearAbility*> UFFXTableLibrary::GetAllFFXGearAbilities(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->GearAbilities.GetAll() : TArray<UFFXGearAbility*>();
}

UFFXMonster* UFFXTableLibrary::GetFFXMonster(const UObject* WorldContextObject, int32 Id)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Monsters.Find(Id) : nullptr;
}

TArray<UFFXMonster*> UFFXTableLibrary::GetAllFFXMonsters(const UObject* WorldContextObject)
{
    const UFFXTableReader* Reader = ReaderOf(WorldContextObject);
    return Reader ? Reader->Monsters.GetAll() : TArray<UFFXMonster*>();
}
