#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXBattleTypes.h"
#include "Templates/PimplPtr.h"
#include "UObject/Object.h"
#include "FFXCombatant.generated.h"

class UFFXBattleSubsystem;
struct FFFXCombatantRecord;

// Someone in a battle, as they are now: the same object from when they join it until it is over, also while they are swapped out. The
// next battle has new ones. Once they are gone it says what they last were. C++ keeps one in a UPROPERTY.
UCLASS(MinimalAPI, BlueprintType)
class UFFXCombatant : public UObject
{
    GENERATED_BODY()

public:
    // They are in the fight. A defeated enemy stays in it until the battle ends, and a member who is swapped out leaves it. An aeon
    // can act just before she is in it, as she is summoned.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsPresent() const;

    // FFX's number for them in battle: 0-6 the party, 7 Seymour, 8-17 the aeons, 20-27 the enemies.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetNumber() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API FString GetName() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsEnemy() const;

    // What FFX's table of monsters says of an enemy; false for anyone else.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool GetMonster(FFFXMonster& Monster) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsDefeated() const;

    // Defeated by damage far beyond their HP, which FFX rewards.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API bool IsOverkilled() const;

    // Who defeated them, or nobody. Someone who falls to poison defeated themselves.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API UFFXCombatant* GetDefeatedBy() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DisplayName = "Get HP"))
    FFXBRIDGE_API int32 GetHp() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DisplayName = "Get Max HP"))
    FFXBRIDGE_API int32 GetMaxHp() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DisplayName = "Get MP"))
    FFXBRIDGE_API int32 GetMp() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle", meta = (DisplayName = "Get Max MP"))
    FFXBRIDGE_API int32 GetMaxMp() const;

    // How far the overdrive gauge is, of Get Max Overdrive.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetOverdrive() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetMaxOverdrive() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetStrength() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetDefense() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetMagic() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetMagicDefense() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetAgility() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetLuck() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetEvasion() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API int32 GetAccuracy() const;

    // The elements their weapon adds to a strike.
    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<EFFXElement> GetStrikeElements() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<EFFXElement> GetAbsorbedElements() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<EFFXElement> GetNullifiedElements() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<EFFXElement> GetHalvedElements() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<EFFXElement> GetWeakToElements() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Battle")
    FFXBRIDGE_API TArray<FFFXCurrentStatus> GetStatuses() const;

    // Bot: For the bridge: what FFX last said of them.
    const FFFXCombatantRecord& GetRecord() const;

private:
    friend class UFFXBattleObjects;

    TPimplPtr<FFFXCombatantRecord> Record;
    UPROPERTY(Transient)
    TObjectPtr<UFFXCombatant> DefeatedBy;
    bool bPresent = false;
};
