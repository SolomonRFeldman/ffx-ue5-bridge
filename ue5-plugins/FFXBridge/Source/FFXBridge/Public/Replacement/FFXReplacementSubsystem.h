#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "UObject/SoftObjectPtr.h"
#include "Replacement/FFXSuppressionChannel.h"
#include "FFXReplacementSubsystem.generated.h"

class AActor;
class UFFXReplacementMap;
struct FFFXBattleEffectRuleKey;
class UNiagaraSystem;

// Bot: Owns the ReplacementMap asset and keeps the mod's suppression snapshot in sync with it:
// published on startup and after every edit. One instance spans editor and PIE sessions.
UCLASS()
class FFXBRIDGE_API UFFXReplacementSubsystem : public UEngineSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;

    UFFXReplacementMap* GetMap();

#if WITH_EDITOR
    // Bot: Editing creates the map asset on first use and saves it after every change.

    // Bot: False only when LevelName is empty (an art-only selection) and Name exists in more
    // than one room.
    bool AddToReplacement(const FString& Name, const FString& LevelName,
                          const TArray<FString>& ShapeNames, const TArray<FSoftObjectPath>& ReplacedBy);

    // Bot: Replacements left with no shapes are dropped.
    void RemoveShapes(const FString& LevelName, const TArray<FString>& ShapeNames);

    TArray<FString> ReplacementNames(const FString& LevelName = FString());

    // Bot: Turns every actor replacement of the model on or off, keeping their ReplacedBy. Turning on a
    // model with none adds one with no ReplacedBy: FFX stops drawing it and nothing spawns.
    void SetActorReplacementsEnabled(const FString& Model, bool bEnabled);

    // Bot: Gives the model an actor replacement spawning ReplacedBy: fills one with no ReplacedBy, else adds one,
    // enabled unless the model's replacements are all off.
    void AddActorReplacedBy(const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy);

    // Bot: Drops the model's actor replacements spawning ReplacedBy. The model's last one stays with no
    // ReplacedBy, so FFX still stops drawing it.
    void RemoveActorReplacedBy(const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy);

    // Bot: Turns on each definition's field effect replacement, adding one under the given name when the
    // definition has none; an existing entry keeps its name.
    void AddFieldEffectReplacements(const TMap<FString, FString>& NamesByDefinition);

    // Bot: Drops every field effect replacement of the definitions; FFX's effect is mirrored again.
    void RemoveFieldEffectReplacements(const TArray<FString>& Definitions);

    // Bot: FFXBattleEffectRuleEdits::Join on the map, then saves and publishes it.
    void SetBattleEffects(const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                          const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy);

    // Bot: FFXBattleEffectRuleEdits::AddStandIn on the map, then saves and publishes it.
    void AddBattleEffectStandIn(const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy);

    // Bot: FFXBattleEffectRuleEdits::RemoveStandIn on the map, then saves and publishes it.
    void RemoveBattleEffectStandIn(const TArray<FFFXBattleEffectRuleKey>& Effects, const FString& Name,
                                   const TSoftObjectPtr<UNiagaraSystem>& Niagara, const TSoftClassPtr<AActor>& ReplacedBy);

    // Bot: FFXBattleEffectRuleEdits::Take on the map, bringing FFX's effects back, then saves and publishes it.
    void RemoveBattleEffects(const TArray<FFFXBattleEffectRuleKey>& Effects);
#endif

    void Publish();

    // Bot: Bumped on every Publish, so readers can tell the map changed.
    uint32 GetRevision() const { return Revision; }

private:
#if WITH_EDITOR
    UFFXReplacementMap* GetOrCreateMap();
    void SaveMap();
#endif

    UPROPERTY(Transient)
    TObjectPtr<UFFXReplacementMap> Map;

    FFXSuppressionChannel Channel;
    uint32 Revision = 0;
};
