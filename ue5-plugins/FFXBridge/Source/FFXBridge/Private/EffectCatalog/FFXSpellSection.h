#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXEffectSection.h"
#include "EffectCatalog/FFXSpellCatalog.h"
#include "Effects/FFXSpellCastChannel.h"

// Bot: The FFX Effects tab's spells: every magic id FFX's commands play, named by those commands and grouped by
// who uses them (party and aeon commands, items, monsters), then magic files no command plays. A row's rule
// replaces the spell whoever casts it.
class FFFXSpellSection : public IFFXEffectSection
{
public:
    virtual FText SearchHint() const override;
    virtual FText DetailHeader() const override;

    virtual void Reload() override;
    virtual TArray<FFFXEffectItemPtr> Build() const override;
    virtual TArray<FString> ExpandedAtStart() const override;

    virtual bool ShowsPlaying() const override { return true; }
    virtual FFFXEffectLiveChange ReadLive() override;
    virtual int32 Playing(const FFFXEffectItem& Effect) const override { return PlayingByMagicId.FindRef(static_cast<int32>(Effect.LiveKey)); }
    virtual bool PlayedThisSession(const FFFXEffectItem& Effect) const override { return PlayedMagicIds.Contains(static_cast<int32>(Effect.LiveKey)); }

    virtual FText Summary() const override;
    virtual FText SummaryTooltip() const override;
    virtual bool HasProblem() const override { return !CatalogProblem.IsEmpty(); }

private:
    FFFXSpellCatalog Catalog;
    FString CatalogProblem;

    FFXSpellCastChannel Channel;
    TArray<FFFXSpellCast> Live;
    TMap<int32, int32> PlayingByMagicId;
    TSet<int32> PlayedMagicIds;
};

#endif
