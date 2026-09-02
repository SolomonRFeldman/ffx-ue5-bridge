#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class FFFXCatalogReplacements;
class SWidget;

// Bot: The Replace column's Blueprint picker: a checklist of every actor Blueprint under /Game. Each
// checked one spawns on every actor of the model.
namespace FFXReplacedByMenu
{
    TSharedRef<SWidget> Make(const FString& ModelPath, TSharedRef<FFFXCatalogReplacements> Replacements);

    // Bot: The model's Blueprints by name, or None.
    FText Label(const FString& ModelPath, const FFFXCatalogReplacements& Replacements);
}

#endif
