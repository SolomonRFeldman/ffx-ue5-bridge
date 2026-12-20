#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "Effects/FFXModelPoint.h"
#include "FFXEffectContext.generated.h"

// Bot: A weapon's elements, as FFX keeps them (ChrRam elem_wpn).
UENUM(BlueprintType, meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EFFXElement : uint8
{
    None    = 0 UMETA(Hidden),
    Fire    = 1 << 0,
    Ice     = 1 << 1,
    Thunder = 1 << 2,
    Water   = 1 << 3,
    Holy    = 1 << 4,
};
ENUM_CLASS_FLAGS(EFFXElement);

// Bot: Which kind of FFX effect a stand-in replaces; it says which of FFFXEffectContext's details are filled.
UENUM(BlueprintType)
enum class EFFXEffectFamily : uint8
{
    FieldEffect,
    Spell,
    BattleEffect,
};

// Bot: Where an fp entry is in FFX's run of it (the values are the mod's FieldEffectRunState).
UENUM(BlueprintType)
enum class EFFXFieldEffectRunState : uint8
{
    Stopped = 0,
    Waiting = 1,
    Running = 2,
    Hidden  = 3,
};

// Bot: The battle character's effect state while FFX's magic DLL plays the spell (the values are FFX's).
UENUM(BlueprintType)
enum class EFFXSpellPhase : uint8
{
    None   = 0 UMETA(Hidden),
    Start  = 4,
    Hit    = 5,
    Finish = 6,
};

// Bot: How a hit went for its target, as FFX's hit record has it (the values are FFX's).
UENUM(BlueprintType)
enum class EFFXHitOutcome : uint8
{
    Landed = 0,
    // Bot: FFX shows "Miss": the target evaded, or the hit's status roll failed.
    Missed = 1,
    // Bot: The target was immune: to the hit's kind of damage or status, or a Nul status took every element it had.
    Immune = 2,
};

// Bot: A character an FFX effect involves, where FFX shows it this tick: a battle character, or for a field effect
// the actor FFX binds it to.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXEffectCharacter
{
    GENERATED_BODY()

    // Bot: FFX's battle character number: 0-6 the party, 7 Seymour, 8-17 the aeons, 20-27 the monsters; -1 for a
    // field actor.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Chr = INDEX_NONE;

    // Bot: False when FFX has no model for it; then Transform and Centre say nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasModel = false;

    // Bot: Where FFX draws its model.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FTransform Transform;

    // Bot: Its Battle Effect Centre model point (Points[16]).
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Centre = FVector::ZeroVector;

    // Bot: Every model point, by EFFXModelPoint, as FFX computes it for its model, or at the FFX_<Point> socket of the
    // UE5 actor showing it; empty without a model.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FVector> Points;

    // Bot: Its model's slot in FFX's actor array, INDEX_NONE without a model.
    int32 ActorSlot = INDEX_NONE;

    // Bot: False when FFX's effect channel didn't list it; then the fields below say nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasBody = false;

    // Bot: Its equipped weapon look (a party member's chr/wep model id), or -1 for none.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 WeaponModel = INDEX_NONE;

    // Bot: e.g. "chr/wep/w007"; empty for none.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString WeaponModelPath;

    UPROPERTY(BlueprintReadOnly, Category = "FFX", meta = (Bitmask, BitmaskEnum = "/Script/FFXBridge.EFFXElement"))
    int32 WeaponElements = 0;

    // Bot: Its height and width as FFX's effects measure them, in UE5 units.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Height = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float Width = 0.f;

    // Bot: How much FFX's effects scale themselves on this character: the larger of Height and Width over FFX's
    // normal size (18 FFX units). 1 is a normal-size character.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float SizeScale = 0.f;

    // Bot: FFX's flying flag: effects can play another version on a flyer, and FFX doesn't raise a flyer's centre by
    // half its height.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bFlying = false;

    // Bot: How high FFX holds it above its formation position, in UE5 units.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    float HoverHeight = 0.f;

    // Bot: FFX's ground id under it, which effects can play a variant for; -1 without a model. 0-7 are what the
    // room's script assigns to the walkmesh's four surface kinds there, 8-9 a character in its swimming motion. Which
    // look each id stands for has not been mapped.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Ground = INDEX_NONE;

    // Bot: Where it stands in formation and walks back to after moving to act: its battle position, raised by its
    // hover height. False when FFX has none for it; then HomePosition says nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasHome = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector HomePosition = FVector::ZeroVector;

    // Bot: While it is dead, the chr that killed it, and whether the killing damage went past its overkill threshold
    // (FFX shows "Overkill"); -1 while it lives.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 KilledBy = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bOverkilled = false;
};

// Bot: One hit FFX applied to a target while the effect played: its damage, as FFX applies it, on the tick it does.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXEffectHit
{
    GENERATED_BODY()

    // Bot: Which of the effect's hits this is, from 0.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Number = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXEffectCharacter Target;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXHitOutcome Outcome = EFFXHitOutcome::Landed;

    // Bot: FFX doubled the damage as a critical hit.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bCritical = false;

    // Bot: The target's Protect halved this physical damage, or its Shell this magical damage.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHalvedByProtect = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHalvedByShell = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesHp = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesMp = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesCtb = false;

    // Bot: Negative heals, as when the target absorbs the element or is healed.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 HpDamage = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MpDamage = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 CtbDamage = 0;
};

// Bot: One fp entry of the loaded room, as FFX runs it.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXFieldEffectDetails
{
    GENERATED_BODY()

    // Bot: e.g. "map/bsil/bsil05".
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Level;

    // Bot: The fp entry's index in its room.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Entry = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXFieldEffectRunState RunState = EFFXFieldEffectRunState::Stopped;

    // Bot: False until FFX has placed it; then Transform is its world matrix, at FFX's own scale.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasTransform = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FTransform Transform;

    // Bot: While FFX binds the entry to a bone of an actor (the context's DrawnOn), that bone's number in the actor's
    // model; -1 when it is not bound to one.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 BoundBone = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXSpellDetails
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MagicId = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXSpellPhase Phase = EFFXSpellPhase::Start;
};

USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXBattleEffectDetails
{
    GENERATED_BODY()

    // Bot: The model whose effect data it plays from, e.g. "chr/mon/m009", or "battle common".
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Source;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXBattleEffectRole Role = EFFXBattleEffectRole::Number;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 EffNo = 0;

    // Bot: FFX can draw one effect on several characters, such as a copy on each target; each gets its own stand-in.
    // Copy numbers this one from 0, in the order FFX first drew on them; CopyCount is how many FFX has drawn on so far.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Copy = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 CopyCount = 1;

    // Bot: Whether FFX has stretched a weapon trail's ribbon; then TrailStart and TrailEnd are its newest points: the
    // FFX_TrailStart and FFX_TrailEnd of the actor showing the weapon of the character it is drawn on, else FFX's.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasTrail = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector TrailStart = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector TrailEnd = FVector::ZeroVector;

    // Bot: FFX's 0x80 is 1.0, so a channel can go over.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FLinearColor TrailColour = FLinearColor::White;
};

// Bot: What FFX's effect knows, for the stand-in replacing it, whichever kind of effect it is. Family says which of
// FieldEffect, Spell and BattleEffect is filled. Targets are in FFX's order (front line first; a multi-hit attack
// lists a target once per hit).
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXEffectContext
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    EFFXEffectFamily Family = EFFXEffectFamily::BattleEffect;

    // Bot: Numbers this play of the effect among its family's, for as long as it plays: a battle effect's instance, a
    // spell's cast counter, a field effect's fp entry.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Instance = 0;

    // Bot: The character it is on: the one FFX draws a battle effect on; for a spell stand-in, the target it sits on
    // (a spell itself is on no one); for a field effect, the actor FFX binds it to a bone of (FieldEffect.BoundBone),
    // with no body. False when it is on no one; then DrawnOn says nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasDrawnOn = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXEffectCharacter DrawnOn;

    // Bot: Whoever FFX says started the effect: a battle effect's owner (for one a character plays on itself, such as
    // a monster's glow or death, that character; a death's killer is the character's KilledBy), a spell's caster.
    // False when there is none; then Attacker says nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasAttacker = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXEffectCharacter Attacker;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXEffectCharacter> Targets;

    // Bot: How many hits FFX has applied while it played; a field effect applies none.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 HitCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXFieldEffectDetails FieldEffect;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXSpellDetails Spell;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXBattleEffectDetails BattleEffect;
};

// Bot: Where a model point of Character is, rotated and scaled as FFX draws its model. Character must have a model.
FFXBRIDGE_API FTransform FFXModelPointTransform(const FFFXEffectCharacter& Character, EFFXModelPoint Point);
