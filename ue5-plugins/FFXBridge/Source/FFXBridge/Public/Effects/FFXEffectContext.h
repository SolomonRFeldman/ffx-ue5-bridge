#pragma once

#include "CoreMinimal.h"
#include "Effects/FFXBattleEffectRole.h"
#include "UObject/Interface.h"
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

// Bot: The battle character's effect state while FFX's magic DLL plays the spell (the values are FFX's).
UENUM(BlueprintType)
enum class EFFXSpellPhase : uint8
{
    None   = 0 UMETA(Hidden),
    Start  = 4,
    Hit    = 5,
    Finish = 6,
};

// Bot: A battle character an FFX effect involves, where FFX shows it this tick.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXEffectCharacter
{
    GENERATED_BODY()

    // Bot: FFX's battle character number: 0-6 the party, 7 Seymour, 8-17 the aeons, 20-27 the monsters.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Chr = INDEX_NONE;

    // Bot: False when FFX has no model for it; then Transform and Centre say nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasModel = false;

    // Bot: Where FFX draws its model.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FTransform Transform;

    // Bot: Its Battle Effect Centre model point, where FFX attaches battle effects to it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FVector Centre = FVector::ZeroVector;

    // Bot: False when the channel that published it carries only the model (spells); then the fields below say nothing.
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

    // Bot: FFX's ground id under it, 0-9, which effects can play a variant for; -1 without a model. Which ground each
    // id is has not been mapped.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Ground = INDEX_NONE;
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

    // Bot: FFX's damage reaction number for the target, as its hit record has it.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Reaction = 0;

    // Bot: FFX's outcome number from the hit record: 1 and 2 make FFX show a popup; what they mean is not measured yet.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 Outcome = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesHp = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesMp = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bDamagesCtb = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 HpDamage = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 MpDamage = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 CtbDamage = 0;
};

// Bot: Which fp entry of which room a field effect stand-in replaces.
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

    // Bot: The definition key its rule matched, 16 hex digits.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FString Definition;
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

    // Bot: The character the stand-in sits on and follows: a battle effect's drawn-on character, the spell target (or
    // caster) its rule places it on. False for field effects; then DrawnOn says nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasDrawnOn = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXEffectCharacter DrawnOn;

    // Bot: Whoever FFX says started the effect: a battle effect's owner (for one a character plays on itself, such as
    // a monster's glow or death, that character), a spell's caster. False when there is none; then Attacker says nothing.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    bool bHasAttacker = false;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXEffectCharacter Attacker;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    TArray<FFFXEffectCharacter> Targets;

    // Bot: How many hits FFX has applied while it played; battle effects only so far.
    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    int32 HitCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXFieldEffectDetails FieldEffect;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXSpellDetails Spell;

    UPROPERTY(BlueprintReadOnly, Category = "FFX")
    FFFXBattleEffectDetails BattleEffect;
};

UINTERFACE(BlueprintType, Blueprintable)
class FFXBRIDGE_API UFFXEffectStandIn : public UInterface
{
    GENERATED_BODY()
};

// Bot: An actor a field effect, spell or battle effect rule spawns (Replaced By) gets these as FFX's effect plays:
// Started once after it spawns, Updated every tick after, Hit each time FFX applies a hit (battle effects so far),
// and Ended just before it is destroyed.
class FFXBRIDGE_API IFFXEffectStandIn
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintNativeEvent, Category = "FFX")
    void OnFFXEffectStarted(const FFFXEffectContext& Context);

    UFUNCTION(BlueprintNativeEvent, Category = "FFX")
    void OnFFXEffectUpdated(const FFFXEffectContext& Context);

    UFUNCTION(BlueprintNativeEvent, Category = "FFX")
    void OnFFXEffectHit(const FFFXEffectContext& Context, const FFFXEffectHit& Hit);

    UFUNCTION(BlueprintNativeEvent, Category = "FFX")
    void OnFFXEffectEnded(const FFFXEffectContext& Context);

    virtual void OnFFXEffectStarted_Implementation(const FFFXEffectContext& Context) {}
    virtual void OnFFXEffectUpdated_Implementation(const FFFXEffectContext& Context) {}
    virtual void OnFFXEffectHit_Implementation(const FFFXEffectContext& Context, const FFFXEffectHit& Hit) {}
    virtual void OnFFXEffectEnded_Implementation(const FFFXEffectContext& Context) {}
};
