#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXGear.generated.h"

class UFFXGearList;
class UFFXPartyMember;
struct FFFXGearPieceRecord;

// A weapon or a piece of armour the party has. It is the same object for as long as they have it in this game, and answers with what is
// true now. Loading a save makes new ones.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, meta = (DontUseGenericSpawnObject = "true"))
class UFFXGear : public UObject
{
    GENERATED_BODY()

public:
    // Whether the party still has it. Once they do not, it has no owner and is not equipped, and the rest stays as it last was.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsPresent() const;

    // Its place among the party's gear, which FFX gives to another piece once this one is gone.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetSlot() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API FString GetName() const;

    // Armour, not a weapon.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsArmor() const;

    // The one who can wear it.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API UFFXPartyMember* GetOwner() const;

    // Whether its owner wears it now.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsEquipped() const;

    // FFX's own number for the strength of its attack, not the damage it does.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetPower() const;

    // What it adds to the chance of a critical hit, in percent.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetCriticalBonus() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API TArray<FFFXGearAbility> GetAbilities() const;

    // How many abilities it has room for, those it has included.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetAbilitySlots() const;

    // One of the seven celestial weapons.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsCelestial() const;

    // Tidus's Brotherhood.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsBrotherhood() const;

    // FFX's menus don't show it.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsHidden() const;

private:
    friend class UFFXGearList;

    static UFFXGear* Make(UFFXGearList& List, const FFFXGearPieceRecord& Piece);
    void Follow(const FFFXGearPieceRecord& Piece);
    void Lose();
    const FFFXGearPieceRecord& Now() const;

    TPimplPtr<FFFXGearPieceRecord> Record;
    bool bPresent = true;
};
