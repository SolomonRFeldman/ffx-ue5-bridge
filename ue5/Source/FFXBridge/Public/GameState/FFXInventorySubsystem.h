#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXInventoryTypes.h"
#include "Templates/PimplPtr.h"
#include "FFXInventorySubsystem.generated.h"

class FFFXInventoryState;
class UFFXGear;
class UFFXGearList;
struct FFFXGearRecord;
struct FFFXInventoryRecord;

// What the party has: gil, items, key items, and its weapons and armour with who wears them.
UCLASS(MinimalAPI)
class UFFXInventorySubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetGil() const;

    // The items the party carries, in the order of FFX's own list.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API const TArray<FFFXHeldItem>& GetItems() const;

    // How many of an item the party carries, by the item's id.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API int32 GetItemCount(int32 ItemId) const;

    // The key items the party has, Al Bhed primers included.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API const TArray<FFFXKeyItem>& GetKeyItems() const;

    // Whether the party has a key item, by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API bool HasKeyItem(int32 KeyItemId) const;

    // Every weapon and piece of armour the party has, worn or not.
    UFUNCTION(BlueprintPure, Category = "FFX|Inventory")
    FFXBRIDGE_API TArray<UFFXGear*> GetGear() const;

    // The party has more or fewer of an item: found, bought, stolen, used or sold.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXItemCountEvent OnItemCountChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXKeyItemEvent OnKeyItemGained;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXKeyItemEvent OnKeyItemLost;

    // Fires for each step as FFX counts a battle's gil up on its results screen.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXGilEvent OnGilChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXGearEvent OnGearGained;

    // They sold it, or the story took it. It answers with what it last was, but has no owner any more.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXGearEvent OnGearLost;

    // A piece got other abilities: the player customized it, or it grew stronger, as the Brotherhood does.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXGearEvent OnGearCustomized;

    // Its owner put it on, in place of what they wore.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXGearEvent OnEquipped;

    // Its owner took it off and wears nothing in its place.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Inventory")
    FFFXGearEvent OnUnequipped;

private:
    void RaiseCarried(const FFFXInventoryRecord& Before, const FFFXInventoryRecord& Now);
    void RaiseGear(const TArray<UFFXGear*>& Had, const FFFXGearRecord& Before, const FFFXGearRecord& Now);
    void RaiseWorn(const TArray<UFFXGear*>& Has, const TArray<UFFXGear*>& Had, const FFFXGearRecord& Before, const FFFXGearRecord& Now);

    UPROPERTY(Transient)
    TObjectPtr<UFFXGearList> Gear;

    // Bot: The pieces the events have told of, one for each of the told record's.
    UPROPERTY(Transient)
    TArray<TObjectPtr<UFFXGear>> ToldGear;

    TPimplPtr<FFFXInventoryState> State;
};
