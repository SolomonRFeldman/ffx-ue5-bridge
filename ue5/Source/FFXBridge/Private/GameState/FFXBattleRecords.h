#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "Effects/FFXBattleParticipant.h"
#include "Effects/FFXEffectContext.h"
#include "GameState/FFXBattleTypes.h"
#include "FFXBattleRecords.generated.h"

class UFFXBattleObjects;
class UFFXTableReader;

// Bot: The channels ffx.battle*, from the mod's BattleRecord.cs and BattleEffectRecords.cs.

USTRUCT()
struct FFFXBattleRecord
{
    GENERATED_BODY()

    UPROPERTY() EFFXBattlePhase Phase = EFFXBattlePhase::None;
    UPROPERTY() EFFXBattleResult Result = EFFXBattleResult::None;
    UPROPERTY() EFFXAmbush Ambush = EFFXAmbush::None;
    UPROPERTY() bool bUnderwater = false;
    UPROPERTY() FString Encounter;
    UPROPERTY() int32 TurnOf = INDEX_NONE;
    UPROPERTY() TArray<int32> TurnOrder;
    UPROPERTY() TArray<int32> FrontLine;
};

// Bot: Someone who can take part in the battle. bInFight is false for the reserves and for aeons not summoned. ActorSlot is where its model is in FFX's actor array, INDEX_NONE without one.
USTRUCT()
struct FFFXCombatantRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Chr = INDEX_NONE;
    UPROPERTY() bool bInFight = false;
    UPROPERTY() FString Name;
    UPROPERTY() int32 ModelId = 0;
    UPROPERTY() int32 ActorSlot = INDEX_NONE;
    UPROPERTY() bool bDead = false;
    UPROPERTY() bool bOverkilled = false;
    UPROPERTY() int32 KilledBy = INDEX_NONE;
    UPROPERTY() int32 Hp = 0;
    UPROPERTY() int32 MaxHp = 0;
    UPROPERTY() int32 Mp = 0;
    UPROPERTY() int32 MaxMp = 0;
    UPROPERTY() int32 Overdrive = 0;
    UPROPERTY() int32 MaxOverdrive = 0;
    UPROPERTY() int32 Strength = 0;
    UPROPERTY() int32 Defense = 0;
    UPROPERTY() int32 Magic = 0;
    UPROPERTY() int32 MagicDefense = 0;
    UPROPERTY() int32 Agility = 0;
    UPROPERTY() int32 Luck = 0;
    UPROPERTY() int32 Evasion = 0;
    UPROPERTY() int32 Accuracy = 0;
    UPROPERTY() TArray<EFFXElement> StrikeElements;
    UPROPERTY() TArray<EFFXElement> AbsorbedElements;
    UPROPERTY() TArray<EFFXElement> NullifiedElements;
    UPROPERTY() TArray<EFFXElement> HalvedElements;
    UPROPERTY() TArray<EFFXElement> WeakToElements;
    UPROPERTY() TArray<FFFXCurrentStatus> Statuses;

    bool operator==(const FFFXCombatantRecord& Other) const = default;
};

USTRUCT()
struct FFFXCombatantsRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXCombatantRecord> Combatants;
};

USTRUCT()
struct FFFXChoiceRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Chooser = INDEX_NONE;
    UPROPERTY() TArray<int32> Commands;
    UPROPERTY() TArray<int32> Targets;
};

USTRUCT()
struct FFFXApRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Chr = INDEX_NONE;
    UPROPERTY() int32 Ap = 0;
};

USTRUCT()
struct FFFXItemRewardRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Id = 0;
    UPROPERTY() int32 Count = 0;
};

USTRUCT()
struct FFFXGearRewardRecord
{
    GENERATED_BODY()

    UPROPERTY() FString Name;
    UPROPERTY() int32 Owner = INDEX_NONE;
    UPROPERTY() bool bIsWeapon = false;
    UPROPERTY() int32 Slots = 0;
    UPROPERTY() TArray<int32> Abilities;
};

USTRUCT()
struct FFFXRewardsRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Gil = 0;
    UPROPERTY() TArray<FFFXApRecord> Ap;
    UPROPERTY() TArray<FFFXItemRewardRecord> Items;
    UPROPERTY() int32 KeyItem = 0;
    UPROPERTY() TArray<FFFXGearRewardRecord> Gear;
};

USTRUCT()
struct FFFXTurnRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Chr = INDEX_NONE;
};

USTRUCT()
struct FFFXActionRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Attacker = INDEX_NONE;
    UPROPERTY() int32 CommandId = INDEX_NONE;
    UPROPERTY() TArray<int32> Targets;
};

USTRUCT()
struct FFFXHitRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Target = INDEX_NONE;
    UPROPERTY() int32 Attacker = INDEX_NONE;
    UPROPERTY() int32 CommandId = INDEX_NONE;
    UPROPERTY() EFFXHitCause Cause = EFFXHitCause::Command;
    UPROPERTY() EFFXHitOutcome Outcome = EFFXHitOutcome::Landed;
    UPROPERTY() TArray<EFFXElement> Elements;
    UPROPERTY() bool bCritical = false;
    UPROPERTY() bool bHalvedByProtect = false;
    UPROPERTY() bool bHalvedByShell = false;
    UPROPERTY() bool bDamagesHp = false;
    UPROPERTY() bool bDamagesMp = false;
    UPROPERTY() bool bDamagesCtb = false;
    UPROPERTY() int32 HpDamage = 0;
    UPROPERTY() int32 MpDamage = 0;
    UPROPERTY() int32 CtbDamage = 0;
};

// Bot: A battle character an effect involves, in FFX's units and render space. HoverHeight is along field y, which points down;
// SizeScale the larger of Height and Width over 18; Ground FFX's ground id 0-9, -1 for none; Home its formation position.
USTRUCT()
struct FFFXEffectCharacterRecord
{
    GENERATED_BODY()

    UPROPERTY() FFFXBattleParticipant Participant;
    UPROPERTY() int32 WeaponModel = INDEX_NONE;
    UPROPERTY() uint8 WeaponElements = 0;
    UPROPERTY() float Height = 0.f;
    UPROPERTY() float Width = 0.f;
    UPROPERTY() float SizeScale = 0.f;
    UPROPERTY() bool bFlying = false;
    UPROPERTY() float HoverHeight = 0.f;
    UPROPERTY() int32 Ground = INDEX_NONE;
    UPROPERTY() bool bHasHome = false;
    UPROPERTY() FVector Home = FVector::ZeroVector;
    UPROPERTY() int32 KilledBy = INDEX_NONE;
    UPROPERTY() bool bOverkilled = false;
};

// Bot: (Caster, Counter) names the cast: the counter numbers the caster's casts. Targets are in FFX's order, Hits all FFX applied
// for it, oldest first.
USTRUCT()
struct FFFXSpellCastRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 MagicId = 0;
    UPROPERTY() EFFXSpellPhase Phase = EFFXSpellPhase::Start;
    UPROPERTY() int32 Caster = INDEX_NONE;
    UPROPERTY() int32 Counter = 0;
    UPROPERTY() TArray<int32> Targets;
    UPROPERTY() TArray<FFFXHitRecord> Hits;
};

USTRUCT()
struct FFFXSpellCastsRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXSpellCastRecord> Casts;
    UPROPERTY() TArray<FFFXEffectCharacterRecord> Characters;
};

// Bot: Source, Role and EffNo are its FFXBattleEffectKey. The trail's points are in FFX render space, its colour's bytes R, G, B, A.
USTRUCT()
struct FFFXBattleEffectRecord
{
    GENERATED_BODY()

    UPROPERTY() int32 Instance = 0;
    UPROPERTY() int32 Source = 0;
    UPROPERTY() EFFXBattleEffectRole Role = EFFXBattleEffectRole::Number;
    UPROPERTY() int32 EffNo = 0;
    UPROPERTY() int32 DrawnOn = INDEX_NONE;
    UPROPERTY() int32 Copy = 0;
    UPROPERTY() int32 CopyCount = 1;
    UPROPERTY() int32 Attacker = INDEX_NONE;
    UPROPERTY() TArray<int32> Targets;
    UPROPERTY() TArray<FFFXHitRecord> Hits;
    UPROPERTY() bool bHasTrail = false;
    UPROPERTY() FVector TrailStart = FVector::ZeroVector;
    UPROPERTY() FVector TrailEnd = FVector::ZeroVector;
    UPROPERTY() uint32 TrailColour = 0;
};

USTRUCT()
struct FFFXBattleEffectsRecord
{
    GENERATED_BODY()

    UPROPERTY() TArray<FFFXBattleEffectRecord> Effects;
    UPROPERTY() TArray<FFFXEffectCharacterRecord> Characters;
};

// Bot: What each record is to a mod, with the details from FFX's tables and the battle's combatants in place of their numbers.
namespace FFXBattleRecords
{
    bool IsEnemy(int32 Chr);
    TArray<FFFXCommand> ToCommands(const TArray<int32>& Ids, const UFFXTableReader& Tables);
    FFFXHit ToHit(const FFFXHitRecord& Record, const UFFXTableReader& Tables, const UFFXBattleObjects& Battle);
    FFFXBattleAction ToAction(const FFFXActionRecord& Record, const UFFXTableReader& Tables, const UFFXBattleObjects& Battle);
    FFFXBattleRewards ToRewards(const FFFXRewardsRecord& Record, const UFFXTableReader& Tables);
}
