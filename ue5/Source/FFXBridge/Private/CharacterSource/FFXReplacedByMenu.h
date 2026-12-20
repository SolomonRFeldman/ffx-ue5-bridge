#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "GameFramework/Actor.h"

class FFFXCatalogReplacements;
class FMenuBuilder;
class SWidget;

// Bot: The Replaced By picker of the Source Catalog's Replace column and the FFX Effects tab: a checklist of every
// actor Blueprint in the authoring root. Each checked one spawns in place of the model or effect.
namespace FFXReplacedByMenu
{
    // Bot: A class as the pickers name it: its asset name without "_C".
    FString ClassName(const TSoftClassPtr<AActor>& Class);

    // Bot: e.g. "BP_BladeTrail + BP_Sparks".
    FString JoinNames(TConstArrayView<TSoftClassPtr<AActor>> Classes);

    // Bot: e.g. "in game: BP_Rosa (ExampleRoomMod)" for the Playing classes outside the authoring root; empty when
    // there are none.
    FString InGameNote(TConstArrayView<TSoftClassPtr<AActor>> Playing);

    // Bot: One toggle per actor Blueprint, after the Picked classes the list lacks (C++ or plugin classes, deleted
    // Blueprints, marked missing), so each can still be unticked.
    void AddChecklist(FMenuBuilder& Menu, TConstArrayView<TSoftClassPtr<AActor>> Picked, TFunction<bool(const TSoftClassPtr<AActor>&)> IsTicked,
                      TFunction<void(const TSoftClassPtr<AActor>&, bool)> SetTicked);

    TSharedRef<SWidget> Make(const FString& ModelPath, TSharedRef<FFFXCatalogReplacements> Replacements);

    // Bot: The model's Blueprints by name, or FFX's actor, with its InGameNote.
    FText Label(const FString& ModelPath, const FFFXCatalogReplacements& Replacements);
}

#endif
