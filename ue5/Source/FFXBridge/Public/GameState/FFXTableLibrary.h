#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "FFXTableLibrary.generated.h"

// Looks things up in FFX's fixed tables, in the game's language. What is true of them now, such as a monster's HP, is not
// here. Looking one up by id returns false for an id FFX doesn't have.
UCLASS(MinimalAPI)
class UFFXTableLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Looks up a command by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Command"))
    static FFXBRIDGE_API bool GetFFXCommand(const UObject* WorldContextObject, int32 Id, FFFXCommand& Command);

    // Lists every command, the monsters' own included.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Commands"))
    static FFXBRIDGE_API TArray<FFFXCommand> GetAllFFXCommands(const UObject* WorldContextObject);

    // Looks up an item by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Item"))
    static FFXBRIDGE_API bool GetFFXItem(const UObject* WorldContextObject, int32 Id, FFFXItem& Item);

    // Lists every item.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Items"))
    static FFXBRIDGE_API TArray<FFFXItem> GetAllFFXItems(const UObject* WorldContextObject);

    // Looks up a key item by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Key Item"))
    static FFXBRIDGE_API bool GetFFXKeyItem(const UObject* WorldContextObject, int32 Id, FFFXKeyItem& KeyItem);

    // Lists every key item.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Key Items"))
    static FFXBRIDGE_API TArray<FFFXKeyItem> GetAllFFXKeyItems(const UObject* WorldContextObject);

    // Looks up an ability of weapons or armour by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Gear Ability"))
    static FFXBRIDGE_API bool GetFFXGearAbility(const UObject* WorldContextObject, int32 Id, FFFXGearAbility& GearAbility);

    // Lists every ability of weapons and armour.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Gear Abilities"))
    static FFXBRIDGE_API TArray<FFFXGearAbility> GetAllFFXGearAbilities(const UObject* WorldContextObject);

    // Looks up a monster by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Monster"))
    static FFXBRIDGE_API bool GetFFXMonster(const UObject* WorldContextObject, int32 Id, FFFXMonster& Monster);

    // Lists every monster.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Monsters"))
    static FFXBRIDGE_API TArray<FFFXMonster> GetAllFFXMonsters(const UObject* WorldContextObject);

    // Looks up a character by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get FFX Character"))
    static FFXBRIDGE_API bool GetFFXCharacter(const UObject* WorldContextObject, int32 Id, FFFXCharacter& Character);

    // Lists every character.
    UFUNCTION(BlueprintCallable, Category = "FFX|Tables", meta = (WorldContext = "WorldContextObject", DisplayName = "Get All FFX Characters"))
    static FFXBRIDGE_API TArray<FFFXCharacter> GetAllFFXCharacters(const UObject* WorldContextObject);
};
