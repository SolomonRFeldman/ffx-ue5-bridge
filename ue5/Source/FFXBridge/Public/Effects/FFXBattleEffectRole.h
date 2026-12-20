#pragma once

#include "CoreMinimal.h"
#include "FFXBattleEffectRole.generated.h"

// Bot: What FFX plays a battle effect as; the mod's BattleEffectRole, same values.
UENUM(BlueprintType)
enum class EFFXBattleEffectRole : uint8
{
    // Bot: Known only by its number in its file.
    Number = 0,
    // Bot: What FFX plays from a character's own effect data when it hits: 8, unless its battle script changes it.
    Hit = 1,
    // Bot: A weapon's trail.
    Trail = 2,
};

// Bot: Whose battle effect a rule key names.
UENUM(BlueprintType)
enum class EFFXBattleEffectSource : uint8
{
    // Bot: One model's own effects. A party member's come from their weapon, so they are the weapon model's.
    OneModel     UMETA(DisplayName = "One model"),
    // Bot: FFX's battle common effect file: status and element auras, enemy death, reflect.
    BattleCommon UMETA(DisplayName = "Battle common"),
};
