#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FFXTableLibrary.generated.h"

class UFFXCommand;
class UFFXGearAbility;
class UFFXItem;
class UFFXKeyItem;
class UFFXMonster;

// Looks things up in FFX's fixed tables, in the game's language. Each is the same object every time, the one the subsystems hand out
// too. Looking one up by id returns none for an id FFX doesn't have. A character is Party's Get Member.
UCLASS(MinimalAPI)
class UFFXTableLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Looks up a command by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Command"))
    static FFXBRIDGE_API UFFXCommand* GetFFXCommand(const UObject* WorldContextObject, int32 Id);

    // Lists every command, the monsters' own included.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Commands"))
    static FFXBRIDGE_API TArray<UFFXCommand*> GetAllFFXCommands(const UObject* WorldContextObject);

    // Looks up an item by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Item"))
    static FFXBRIDGE_API UFFXItem* GetFFXItem(const UObject* WorldContextObject, int32 Id);

    // Lists every item.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Items"))
    static FFXBRIDGE_API TArray<UFFXItem*> GetAllFFXItems(const UObject* WorldContextObject);

    // Looks up a key item by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Key Item"))
    static FFXBRIDGE_API UFFXKeyItem* GetFFXKeyItem(const UObject* WorldContextObject, int32 Id);

    // Lists every key item.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Key Items"))
    static FFXBRIDGE_API TArray<UFFXKeyItem*> GetAllFFXKeyItems(const UObject* WorldContextObject);

    // Looks up an ability of weapons or armour by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Gear Ability"))
    static FFXBRIDGE_API UFFXGearAbility* GetFFXGearAbility(const UObject* WorldContextObject, int32 Id);

    // Lists every ability of weapons and armour.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Gear Abilities"))
    static FFXBRIDGE_API TArray<UFFXGearAbility*> GetAllFFXGearAbilities(const UObject* WorldContextObject);

    // Looks up a monster by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Monster"))
    static FFXBRIDGE_API UFFXMonster* GetFFXMonster(const UObject* WorldContextObject, int32 Id);

    // Lists every monster.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Monsters"))
    static FFXBRIDGE_API TArray<UFFXMonster*> GetAllFFXMonsters(const UObject* WorldContextObject);
};
