#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: A magic id as the catalog lists it: Group says which commands play it (Commands, Items, Monsters, NoCommand),
// Names are those commands' names, and bHasFile whether its magic_NNNN.dll exists.
struct FFFXCatalogSpell
{
    int32 MagicId = 0;
    FString Group;
    TArray<FString> Names;
    bool bHasFile = false;
};

// Bot: Every spell FFX can play, extract/effects/spells.json, written by Dump FFX (SpellCatalog.cs).
struct FFFXSpellCatalog
{
    TArray<FFFXCatalogSpell> Spells;
    TArray<FString> Unresolved;

    // Bot: False with OutProblem when there is no catalog yet or it isn't one this editor reads.
    static bool Load(FFFXSpellCatalog& Out, FString& OutProblem);
};

#endif
