#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXBattleEffectCatalog.h"
#include "EffectCatalog/FFXEffectSection.h"
#include "Effects/FFXBattleEffectChannel.h"

// Bot: The FFX Effects tab's battle effects: every one the mod's catalog knows and every one seen playing, grouped as
// every model, each party member's weapon looks, aeons, monsters and battle common. An every-model row sets that role or
// number on every model with a row for it, as a field effect's shared row sets every room's entries.
class FFFXBattleEffectSection : public IFFXEffectSection
{
public:
    virtual FText SearchHint() const override;
    virtual FText DetailHeader() const override;

    virtual void Reload() override;
    virtual TArray<FFFXEffectItemPtr> Build() const override;
    virtual TArray<FString> ExpandedAtStart() const override;

    virtual bool ShowsPlaying() const override { return true; }
    virtual FFFXEffectLiveChange ReadLive() override;
    virtual int32 Playing(const FFFXEffectItem& Effect) const override { return PlayingByKey.FindRef(static_cast<int32>(Effect.LiveKey)); }
    virtual bool PlayedThisSession(const FFFXEffectItem& Effect) const override { return PlayedKeys.Contains(static_cast<int32>(Effect.LiveKey)); }

    virtual FText Summary() const override;
    virtual FText SummaryTooltip() const override;
    virtual bool HasProblem() const override { return !CatalogProblem.IsEmpty(); }

private:
    FFFXBattleEffectCatalog Catalog;
    FString CatalogProblem;
    FFFXSeenBattleEffects Seen;

    FFXBattleEffectChannel Channel;
    TArray<FFFXBattleEffect> Live;
    TArray<FFFXBattleEffectCharacter> LiveCharacters;
    TMap<int32, int32> PlayingByKey;
    TSet<int32> PlayedKeys;
};

#endif
