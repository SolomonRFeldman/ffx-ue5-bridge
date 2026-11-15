#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Replacement/FFXReplacementMap.h"

// Bot: The editor's edits to a ReplacementMap's actor and effect rules, for UFFXReplacementSubsystem::EditMap. Each
// says whether it changed the map. As an actor's Replaced By, the stand-ins at a key add up, each spawning its own;
// dropping the last leaves FFX's own hidden there, and Remove brings it back.
namespace FFXActorRuleEdits
{
    // Bot: Turns every actor replacement of Model on or off, keeping their ReplacedBy. Turning on a model with none
    // adds one with no ReplacedBy: FFX stops drawing it and nothing spawns.
    FFXBRIDGE_API bool SetEnabled(UFFXReplacementMap& Map, const FString& Model, bool bEnabled);

    // Bot: Enabled unless Model's replacements are all off.
    FFXBRIDGE_API bool AddStandIn(UFFXReplacementMap& Map, const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool RemoveStandIn(UFFXReplacementMap& Map, const FString& Model, const TSoftClassPtr<AActor>& ReplacedBy);
}

namespace FFXSpellRuleEdits
{
    FFXBRIDGE_API bool AddStandIn(UFFXReplacementMap& Map, int32 MagicId, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool RemoveStandIn(UFFXReplacementMap& Map, int32 MagicId, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool HideOnly(UFFXReplacementMap& Map, int32 MagicId, const FString& Name);
    FFXBRIDGE_API bool Remove(UFFXReplacementMap& Map, int32 MagicId);
}

// Bot: A definition's rules are one group: a row's entries join its rules.
namespace FFXFieldEffectRuleEdits
{
    FFXBRIDGE_API bool AddStandIn(UFFXReplacementMap& Map, uint64 Definition, const TArray<FFFXFieldEffectEntry>& Entries, const FString& Name,
                                  const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool RemoveStandIn(UFFXReplacementMap& Map, uint64 Definition, const TArray<FFFXFieldEffectEntry>& Entries, const FString& Name,
                                     const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool HideOnly(UFFXReplacementMap& Map, uint64 Definition, const TArray<FFFXFieldEffectEntry>& Entries, const FString& Name);
    FFXBRIDGE_API bool Remove(UFFXReplacementMap& Map, const TArray<FFFXFieldEffectEntry>& Entries);
}

// Bot: Keys are FFXBattleEffectKey rule keys, all of one every-model row (FFXBattleEffectKey::EveryModelRowOf), whose
// rules are one group.
namespace FFXBattleEffectRuleEdits
{
    FFXBRIDGE_API bool AddStandIn(UFFXReplacementMap& Map, const TArray<int32>& Keys, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool RemoveStandIn(UFFXReplacementMap& Map, const TArray<int32>& Keys, const FString& Name, const TSoftClassPtr<AActor>& ReplacedBy);
    FFXBRIDGE_API bool HideOnly(UFFXReplacementMap& Map, const TArray<int32>& Keys, const FString& Name);
    FFXBRIDGE_API bool Remove(UFFXReplacementMap& Map, const TArray<int32>& Keys);
}

#endif
