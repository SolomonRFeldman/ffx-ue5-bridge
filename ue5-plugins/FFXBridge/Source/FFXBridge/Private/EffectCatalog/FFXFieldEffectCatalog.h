#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

// Bot: A field effect definition as the catalog lists it: its kind (e.g. "mesh + sprites"), every room and battle map
// it is in, and the models event scripts attach it to with the number of levels doing so, most first.
struct FFFXCatalogFieldEffect
{
    uint64 Definition = 0;
    FString Kind;
    TArray<FString> Levels;
    TArray<TPair<FString, int32>> Models;
};

// Bot: A room's or battle map's fp entries, each by its definition and the models it is attached to; the index is the
// entry index.
struct FFFXCatalogFieldLevel
{
    FString Level;
    TArray<uint64> Entries;
    TArray<TArray<FString>> EntryModels;
};

// Bot: The field effects in every room and battle map, extract/effects/field_effects.json, written by Dump FFX
// (FieldEffectCatalogWriter.cs).
struct FFFXFieldEffectCatalog
{
    TArray<FFFXCatalogFieldLevel> Levels;
    TMap<uint64, FFFXCatalogFieldEffect> Definitions;
    TArray<FString> Unresolved;

    // Bot: False with OutProblem when there is no catalog yet or it can't be read.
    static bool Load(FFFXFieldEffectCatalog& Out, FString& OutProblem);
};

#endif
