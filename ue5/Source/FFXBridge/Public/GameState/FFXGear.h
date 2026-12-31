#pragma once

#include "CoreMinimal.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXGear.generated.h"

class UFFXGearAbility;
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
    // Whether the party still has it. Once they do not, it is not equipped, and the rest stays as it last was.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsPresent() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API FString GetName() const;

    // Armour, not a weapon.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsArmor() const;

    // Who it is for, the only one who can wear it. Still told once the party does not have it any more.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API UFFXPartyMember* GetPartyMember() const;

    // Whether they wear it now.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool IsEquipped() const;

    // FFX's own number for the strength of its attack, not the damage it does.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetPower() const;

    // What it adds to the chance of a critical hit, in percent.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetCriticalBonus() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API TArray<UFFXGearAbility*> GetAbilities() const;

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
