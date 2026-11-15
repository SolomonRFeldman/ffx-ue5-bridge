#pragma once

#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "UObject/SoftObjectPtr.h"
#include "Replacement/FFXEffectRules.h"
#include "Replacement/FFXSuppressionChannel.h"
#include "FFXReplacementSubsystem.generated.h"

class UFFXReplacementMap;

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

    // Bot: Runs Edit on the map (FFXRuleEdits.h has the rule edits), creating the map on first use; when Edit says
    // it changed the map, saves and publishes it.
    void EditMap(TFunctionRef<bool(UFFXReplacementMap&)> Edit);
#endif

    void Publish();

    // Bot: Bumped on every Publish, so readers can tell the map changed.
    uint32 GetRevision() const { return Revision; }

    // Bot: The map's effect rules, as of the last Publish.
    const TFFXEffectRules<FFFXFieldEffectEntry>& GetFieldEffectRules() const { return FieldEffectRules; }
    const TFFXEffectRules<int32>& GetSpellRules() const { return SpellRules; }
    const TFFXEffectRules<int32>& GetBattleEffectRules() const { return BattleEffectRules; }

private:
#if WITH_EDITOR
    UFFXReplacementMap* GetOrCreateMap();
    void SaveMap();
#endif

    UPROPERTY(Transient)
    TObjectPtr<UFFXReplacementMap> Map;

    FFXSuppressionChannel Channel;
    uint32 Revision = 0;
    TFFXEffectRules<FFFXFieldEffectEntry> FieldEffectRules;
    TFFXEffectRules<int32> SpellRules;
    TFFXEffectRules<int32> BattleEffectRules;
};
