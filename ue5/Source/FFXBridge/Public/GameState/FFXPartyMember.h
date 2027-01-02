#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXPartyTypes.h"
#include "UObject/Object.h"
#include "FFXPartyMember.generated.h"

class FFFXPartyState;
class UFFXActor;
class UFFXCommand;
class UFFXGear;
class UFFXOverdrive;
class UFFXPartySubsystem;
class UFFXStats;
struct FFFXLearnedRecord;
struct FFFXMemberRecord;

// One of the party, Seymour or an aeon, in the party now or not. Each is the same object for as long as the game runs, through loaded
// saves too, and answers with what is true now. In a battle that is how they are there.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, Within = FFXPartySubsystem, meta = (DontUseGenericSpawnObject = "true"))
class UFFXPartyMember : public UObject
{
    GENERATED_BODY()

public:
    // FFX's own number for them: 0-6 the party, 7 Seymour, 8-17 the aeons.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetId() const;

    // The player's name for them, or FFX's own in the game's language.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API FString GetName() const;

    // Whether they are in the party now, or for an aeon, whether Yuna has it.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API bool IsInParty() const;

    // Whether they are one of the up to three who fight.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API bool IsInFrontline() const;

    // 0 while knocked out. FFX brings the fallen back with 1 as a battle ends.
    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get HP"))
    FFXBRIDGE_API int32 GetHp() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get Max HP"))
    FFXBRIDGE_API int32 GetMaxHp() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get MP"))
    FFXBRIDGE_API int32 GetMp() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get Max MP"))
    FFXBRIDGE_API int32 GetMaxMp() const;

    // Their strength, defense and so on.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API UFFXStats* GetStats() const;

    // Their overdrive: its name, gauge, modes and the overdrives in it.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API UFFXOverdrive* GetOverdrive() const;

    // The skills, spells, overdrives and so on they have learned, as FFX's menus list them. The category of each tells which, and
    // is never None.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API TArray<UFFXCommand*> GetAbilities() const;

    // Whether they have learned an ability, by its id.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API bool HasAbility(int32 CommandId) const;

    // The AP they have towards their next sphere level.
    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get AP"))
    FFXBRIDGE_API int32 GetAp() const;

    // The AP their next sphere level takes in all, those they have included. 0 for an aeon, which gains none.
    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get AP For Next Sphere Level"))
    FFXBRIDGE_API int32 GetApForNextSphereLevel() const;

    // The sphere levels they have left to move with on the Sphere Grid.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetSphereLevels() const;

    // How many enemies they have defeated.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API int32 GetEnemiesDefeated() const;

    // The weapon they wear, or none.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API UFFXGear* GetWeapon() const;

    // The armour they wear, or none.
    UFUNCTION(BlueprintPure, Category = "FFX|Party")
    FFXBRIDGE_API UFFXGear* GetArmor() const;

    // The actors that are them in the room or battle, also those FFX doesn't draw. Mostly one. As an aeon is summoned it can have
    // several, one for each model in the scene. Empty while FFX has none.
    UFUNCTION(BlueprintPure, Category = "FFX|Party", meta = (DisplayName = "Get FFX Actors"))
    FFXBRIDGE_API TArray<UFFXActor*> GetActors() const;

    // They have more or less HP, in a battle or out of it. Like the maximum, MP, stats, levels and abilities, only told of while they
    // are in the party.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party", meta = (DisplayName = "On HP Changed"))
    FFFXPartyMemberEvent OnHpChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Party", meta = (DisplayName = "On Max HP Changed"))
    FFFXPartyMemberEvent OnMaxHpChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Party", meta = (DisplayName = "On MP Changed"))
    FFFXPartyMemberEvent OnMpChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Party", meta = (DisplayName = "On Max MP Changed"))
    FFFXPartyMemberEvent OnMaxMpChanged;

    // They have another stat, such as strength.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXPartyMemberEvent OnStatsChanged;

    // They have gained sphere levels to spend.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXSphereLevelEvent OnSphereLevelGained;

    // Fires once for each ability learned.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXAbilityEvent OnAbilityLearned;

    // They put on a weapon or armour, in place of what they wore.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXMemberGearEvent OnEquipped;

    // They took off a weapon or armour and wear nothing in its place.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Party")
    FFFXMemberGearEvent OnUnequipped;

private:
    friend class UFFXOverdrive;
    friend class UFFXPartySubsystem;

    static UFFXPartyMember* Make(UFFXPartySubsystem& Party, const FFFXPartyState& State, int32 Id);

    const FFFXMemberRecord& Now() const;
    const FFFXLearnedRecord& Learned() const;
    UFFXGear* FindWorn(bool bArmor) const;

    // Bot: Its outer's, the party subsystem.
    const FFFXPartyState* State = nullptr;
    int32 Id = INDEX_NONE;

    UPROPERTY(Transient)
    TObjectPtr<UFFXStats> Stats;

    UPROPERTY(Transient)
    TObjectPtr<UFFXOverdrive> Overdrive;
};
