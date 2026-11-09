#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/SoftObjectPtr.h"
#include "Effects/FFXBattleEffectRole.h"
#include "Effects/FFXModelPoint.h"
#include "FFXReplacementMap.generated.h"

class AActor;
class UNiagaraSystem;

// Bot: One named replacement within one room: the FFX shapes that stop being captured, and the
// placed UE5 actors that stand in for them. Empty ReplacedBy means the FFX asset is simply deleted.
USTRUCT()
struct FFFXReplacement
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Name;

    // Bot: The scene key the whole system shares: FFX's own level name, e.g. "map/bsil/bsil05".
    // The room's cluster paths embed it whatever address scheme the game loads them under.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString LevelName;

    // Bot: Shape names as authored in the asset file - never runtime ids.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FString> ShapeNames;

    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FSoftObjectPath> ReplacedBy;
};

// An FFX model to replace.
USTRUCT()
struct FFFXActorReplacement
{
    GENERATED_BODY()

    // Every FFX actor using this model is replaced, e.g. chr/pc/c001.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Model;

    // Asset spawned in place of the FFX actor.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftClassPtr<AActor> ReplacedBy;

    // Turn off to bring FFX's model back without losing this entry.
    UPROPERTY(EditAnywhere, Category = "FFX")
    bool bEnabled = true;
};

// Bot: An FFX field effect to replace in every room it appears in. FFX keeps drawing it natively; UE5
// stops mirroring it and spawns Niagara or ReplacedBy wherever FFX runs it. Neither set: it is only hidden.
USTRUCT(BlueprintType)
struct FFFXFieldEffectReplacement
{
    GENERATED_BODY()

    // Bot: The effect's definition: 16 hex digits, as the FFX Proxies import labels it.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Definition;

    // Bot: A human label, e.g. "Save sphere"; defaults to the kind and room it was first marked in.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Name;

    // Bot: Spawned at the effect while FFX runs it. Set this or ReplacedBy, not both.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftObjectPtr<UNiagaraSystem> Niagara;

    // Bot: Actor spawned at the effect while FFX runs it. Set this or Niagara, not both.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftClassPtr<AActor> ReplacedBy;

    // Bot: Turn off to bring FFX's effect back without losing this entry.
    UPROPERTY(EditAnywhere, Category = "FFX")
    bool bEnabled = true;
};

// Bot: Who a spell's stand-in goes on.
UENUM(BlueprintType)
enum class EFFXSpellPlaceOn : uint8
{
    EachTarget UMETA(DisplayName = "Each Target", ToolTip = "One stand-in on every target of the cast."),
    Caster     UMETA(ToolTip = "One stand-in on whoever casts it."),
};

// Bot: When in FFX's spell its stand-in appears.
UENUM(BlueprintType)
enum class EFFXSpellStartAt : uint8
{
    Hit       UMETA(ToolTip = "When FFX's spell hits its targets."),
    CastStart UMETA(DisplayName = "Cast Start", ToolTip = "When FFX's spell starts playing, after the caster's cast motion."),
};

// Bot: An FFX spell to replace whoever casts it. FFX keeps playing it natively (its damage and timing depend on
// it); UE5 stops mirroring it and spawns Niagara or ReplacedBy on its targets or caster from its StartAt until
// the cast ends. Neither set: it is only hidden.
USTRUCT(BlueprintType)
struct FFFXSpellReplacement
{
    GENERATED_BODY()

    // Bot: The spell's magic id: the number in its magic_NNNN file, e.g. 82 for Fira.
    UPROPERTY(EditAnywhere, Category = "FFX")
    int32 MagicId = 0;

    // Bot: A human label, e.g. "Fira".
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Name;

    // Bot: Spawned for the spell. Set this or ReplacedBy, not both.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftObjectPtr<UNiagaraSystem> Niagara;

    // Bot: Actor spawned for the spell. Set this or Niagara, not both.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftClassPtr<AActor> ReplacedBy;

    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXSpellPlaceOn PlaceOn = EFFXSpellPlaceOn::EachTarget;

    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXSpellStartAt StartAt = EFFXSpellStartAt::Hit;

    // Bot: Where on whoever it's placed on it sits and follows: one of FFX's model points, as that model places
    // it. Effect Centre is the point FFX's spells use most.
    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXModelPoint Anchor = EFFXModelPoint::EffectCentre;

    // Bot: Turn off to bring FFX's spell back without losing this entry.
    UPROPERTY(EditAnywhere, Category = "FFX")
    bool bEnabled = true;
};

// Bot: One battle effect, as FFX names it: a model's number or role, or a battle common number.
USTRUCT(BlueprintType)
struct FFFXBattleEffectRuleKey
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXBattleEffectSource Source = EFFXBattleEffectSource::OneModel;

    // Bot: A model path such as chr/mon/m117; a party member's effects are their weapon's, such as chr/wep/w007.
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (EditCondition = "Source == EFFXBattleEffectSource::OneModel", EditConditionHides))
    FString Model;

    // Bot: Which of its effects: a role, whatever number FFX plays it as, or one number. Battle common has only numbers.
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (EditCondition = "Source != EFFXBattleEffectSource::BattleCommon", EditConditionHides))
    EFFXBattleEffectRole Effect = EFFXBattleEffectRole::Number;

    // Bot: The effect's number in its file; ffx.BattleEffects.Log names the ones playing.
    UPROPERTY(EditAnywhere, Category = "FFX", meta = (EditCondition = "Source == EFFXBattleEffectSource::BattleCommon || Effect == EFFXBattleEffectRole::Number", EditConditionHides, ClampMin = "0", ClampMax = "4095"))
    int32 EffNo = 0;

    bool NamesModel() const { return Source == EFFXBattleEffectSource::OneModel; }
    bool UsesEffNo() const { return !NamesModel() || Effect == EFFXBattleEffectRole::Number; }

    // Bot: Equal when they name the same effect, whatever the fields the key does not use hold.
    bool operator==(const FFFXBattleEffectRuleKey& Other) const
    {
        return Source == Other.Source && (!NamesModel() || (Model == Other.Model && Effect == Other.Effect))
            && (!UsesEffNo() || EffNo == Other.EffNo);
    }
};

inline uint32 GetTypeHash(const FFFXBattleEffectRuleKey& Key)
{
    uint32 Hash = ::GetTypeHash(Key.Source);
    if (Key.NamesModel()) Hash = HashCombine(Hash, HashCombine(GetTypeHash(Key.Model), ::GetTypeHash(Key.Effect)));
    return Key.UsesEffNo() ? HashCombine(Hash, ::GetTypeHash(Key.EffNo)) : Hash;
}

// Bot: A battle effect to replace on whoever plays it, at the effects it lists: from FFX's battle common effect file
// (status and element auras, enemy death, reflect) or from models' own effect data (attack hits, weapon trails, a
// monster's glow). FFX keeps playing them natively; UE5 stops mirroring them and spawns Niagara or ReplacedBy on the
// character each is drawn on, for as long as FFX plays it. Neither set: they are only hidden. Every enabled rule
// listing an effect, by its number or its role on its model, spawns its own stand-in there.
USTRUCT(BlueprintType)
struct FFFXBattleEffectReplacement
{
    GENERATED_BODY()

    // Bot: A human label, e.g. "Enemy death"; the FFX Effects tab names it after the row it was set on.
    UPROPERTY(EditAnywhere, Category = "FFX")
    FString Name;

    // Bot: The effects it covers; the FFX Effects tab's Every model rows list every model's here at once.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXBattleEffectRuleKey> Effects;

    // Bot: Spawned for the effect. Set this or ReplacedBy, not both.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftObjectPtr<UNiagaraSystem> Niagara;

    // Bot: Actor spawned for the effect. Set this or Niagara, not both.
    UPROPERTY(EditAnywhere, Category = "FFX")
    TSoftClassPtr<AActor> ReplacedBy;

    // Bot: Where on the character it sits and follows. FFX attaches battle effects at Battle Effect Centre.
    UPROPERTY(EditAnywhere, Category = "FFX")
    EFFXModelPoint Anchor = EFFXModelPoint::BattleEffect;

    // Bot: Turn off to bring FFX's effect back without losing this entry.
    UPROPERTY(EditAnywhere, Category = "FFX")
    bool bEnabled = true;
};

// Bot: The ReplacementMap: which FFX identities are superseded by UE5. Every shape of every
// replacement, every actor replacement's model, every field effect replacement's definition, every spell
// replacement's magic id and the effects battle effect replacements list join the suppression set the mod receives; what stands in the asset's place is entirely UE5's
// business.
UCLASS()
class FFXBRIDGE_API UFFXReplacementMap : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, Category = "FFX")
    TArray<FFFXReplacement> Replacements;

    // Replaces FFX actors with UE5 ones. An FFX actor with no replacement marked simply disappears.
    UPROPERTY(EditAnywhere, Category = "FFX|Actors")
    TArray<FFFXActorReplacement> ActorReplacements;

    // Bot: Hides FFX field effects in UE5, each everywhere its definition appears, and spawns their stand-ins.
    UPROPERTY(EditAnywhere, Category = "FFX|Effects")
    TArray<FFFXFieldEffectReplacement> FieldEffectReplacements;

    // Bot: Hides FFX spells in UE5, whoever casts them, and spawns their stand-ins on the targets or caster.
    UPROPERTY(EditAnywhere, Category = "FFX|Effects")
    TArray<FFFXSpellReplacement> SpellReplacements;

    // Bot: Hides FFX's battle effects in UE5 at the effects each rule lists, on whoever plays them, and spawns their stand-ins.
    UPROPERTY(EditAnywhere, Category = "FFX|Effects")
    TArray<FFFXBattleEffectReplacement> BattleEffectReplacements;

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
