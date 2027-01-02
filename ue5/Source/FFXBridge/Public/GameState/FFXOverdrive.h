#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXPartyTypes.h"
#include "UObject/Object.h"
#include "FFXOverdrive.generated.h"

class UFFXCommand;

// A party member's overdrive, such as Auron's Bushido: the overdrives in it, how full its gauge is, and what fills it. It stays the
// same object for as long as they do, and answers with what is true now.
UCLASS(MinimalAPI, BlueprintType, NotBlueprintable, Within = FFXPartyMember, meta = (DisplayName = "FFX Overdrive", DontUseGenericSpawnObject = "true"))
class UFFXOverdrive final : public UObject
{
    GENERATED_BODY()

public:
    // FFX's name for it, such as Bushido. Empty for an aeon, as FFX has none.
    UFUNCTION(BlueprintPure, Category = "FFX|Overdrive")
    FFXBRIDGE_API FString GetName() const;

    // The overdrives they have learned, such as Dragon Fang, which are among their abilities too. None for Yuna, whose overdrive
    // summons one of her aeons.
    UFUNCTION(BlueprintPure, Category = "FFX|Overdrive")
    FFXBRIDGE_API TArray<UFFXCommand*> GetCommands() const;

    // How full the gauge is, from 0 to 1.
    UFUNCTION(BlueprintPure, Category = "FFX|Overdrive")
    FFXBRIDGE_API float GetGauge() const;

    // Whether the gauge is full.
    UFUNCTION(BlueprintPure, Category = "FFX|Overdrive")
    FFXBRIDGE_API bool IsReady() const;

    // The mode that fills the gauge now.
    UFUNCTION(BlueprintPure, Category = "FFX|Overdrive")
    FFXBRIDGE_API EFFXOverdriveMode GetMode() const;

    // The modes they can choose from.
    UFUNCTION(BlueprintPure, Category = "FFX|Overdrive")
    FFXBRIDGE_API TArray<EFFXOverdriveMode> GetLearnedModes() const;
};
