#pragma once

#include "CoreMinimal.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Replacement/FFXEffectRules.h"
#include "StandIns/FFXStandInDiscovery.h"

// Bot: One stand-in Blueprint on one FFX model: what spawns (null when it only claims it) and the Blueprint itself.
struct FFFXActorStandIn
{
    FString Model;
    TSoftClassPtr<AActor> ReplacedBy;
    TSoftClassPtr<AActor> StandIn;
};

// The stand-ins of the project and every listed mod folded into one, with the shapes their room levels' replacements
// claim. Shape suppression is what each room's kept replacements list (FFXRoomRoles). Each FFX model and effect is
// replaced by the highest-priority mod whose stand-ins claim it, all of whose stand-ins there stack; additions all
// stack, whoever replaces it. A party member's weapon no stand-in replaces is realized (AFFXRealizedWeapon) while a
// stand-in replaces that party member.
struct FFXBRIDGE_API FFXEffectiveReplacements
{
    // Bot: StandIns highest priority first, as FFXStandInDiscovery gathers them.
    static FFXEffectiveReplacements Merge(const TArray<FFXStandInAsset>& StandIns, const TArray<FFXRoomLevelAsset>& RoomLevels);

    // (level or model, shape) pairs; an empty shape covers every shape of a model.
    TArray<TPair<FString, FString>> Suppression;

    // Bot: Effect rules' RuleIndex is the stand-in's index in StandIns.
    TArray<FFFXActorStandIn> ActorReplacements;
    TArray<FFFXActorStandIn> ActorAdditions;
    TFFXEffectRules<FFFXFieldEffectEntry> FieldEffectRules;
    TFFXEffectRules<int32> SpellRules;
    TFFXEffectRules<int32> BattleEffectRules;

private:
    void AddRealizedWeapons(const TSet<FString>& ReplacedModels);
    void AddReplacement(const FFFXActorStandIn& Replacement);
};
