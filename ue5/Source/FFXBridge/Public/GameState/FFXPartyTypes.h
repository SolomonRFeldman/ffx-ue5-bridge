#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXTableTypes.h"
#include "FFXPartyTypes.generated.h"

class UFFXGear;
class UFFXPartyMember;

// What fills a character's overdrive gauge.
// Bot: Numbered as the mod's FfxOverdriveMode.
UENUM(BlueprintType)
enum class EFFXOverdriveMode : uint8
{
    Warrior,
    Comrade,
    Stoic,
    Healer,
    Tactician,
    Victim,
    Dancer,
    Avenger,
    Slayer,
    Hero,
    Rook,
    Victor,
    Coward,
    Ally,
    Sufferer,
    Daredevil,
    Loner,
    AeonsOnly = 19
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FFFXPartyEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXPartyMemberEvent, UFFXPartyMember*, Member);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXSphereLevelEvent, UFFXPartyMember*, Member, int32, LevelsGained);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXAbilityEvent, UFFXPartyMember*, Member, const FFFXCommand&, Ability);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FFFXMemberGearEvent, UFFXPartyMember*, Member, UFFXGear*, Gear);
