#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Effects/FFXBattleEffectRole.h"

// Bot: One effect of a model's own effect data as the mod's catalog lists it: Origin is how the mod knows it
// (Engine, Script, HitOverride), PlayedBy the monsters whose battle scripts play it. bDrawsPerTarget: FFX draws a
// copy of it on each of its owner's targets, so a stand-in gets one copy per target.
struct FFFXCatalogBattleEffect
{
    EFFXBattleEffectRole Role = EFFXBattleEffectRole::Number;
    int32 EffNo = 0;
    FString Origin;
    FString Name;
    TArray<FString> PlayedBy;
    bool bDrawsPerTarget = false;
};

// Bot: A model battle effects come from: a party member's weapon look (Group is its owner) or a monster's model.
struct FFFXCatalogEffectModel
{
    uint16 ModelId = 0;
    FString Group;
    TArray<FString> Names;
    TArray<FFFXCatalogBattleEffect> Effects;
};

struct FFFXCatalogCommonEffect
{
    int32 EffNo = 0;
    TArray<FString> Names;
    bool bDrawsPerTarget = false;
};

// Bot: The mod's battle effect catalog, extract/effects/battle_effects.json, written by Dump FFX
// (BattleEffectCatalogWriter.cs).
struct FFFXBattleEffectCatalog
{
    TArray<FFFXCatalogBattleEffect> EveryModel;
    TArray<FFFXCatalogEffectModel> Models;
    TArray<FFFXCatalogCommonEffect> BattleCommon;
    TArray<FString> Unresolved;

    // Bot: False with OutProblem set when there is no catalog yet or it isn't one this editor reads.
    static bool Load(FFFXBattleEffectCatalog& Out, FString& OutProblem);
};

// Bot: Battle effects seen playing, kept between editor sessions (Saved/FFXBridge/SeenBattleEffects.json), so an
// effect the catalog can't know of stays listed once FFX has played it. Each is FFXBattleEffectKey::Pack of the
// effect's source, role and number.
class FFFXSeenBattleEffects
{
public:
    void Load();
    // Bot: True when it is new; the file is saved at once.
    bool Add(int32 Identity);
    const TSet<int32>& Get() const { return Identities; }

private:
    void Save() const;

    TSet<int32> Identities;
};

#endif
