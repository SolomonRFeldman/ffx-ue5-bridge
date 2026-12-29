#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXEffectSection.h"
#include "EffectCatalog/FFXLevelEffectCatalog.h"
#include "GameState/FFXLevelSubsystem.h"
#include "Replacement/FFXReplacementKeys.h"

// Bot: The FFX Effects tab's level effects: the definitions shared by many rooms, then every room and battle map by
// area, each with its definitions and the fp entries using them. A shared row sets the definition's entries in every
// room at once, a room row that room's. Rows play by Id: the loaded room's row of a running entry's definition, and
// that definition's shared row.
class FFFXLevelEffectSection : public IFFXEffectSection
{
public:
    virtual FText SearchHint() const override;
    virtual FText DetailHeader() const override;

    virtual void Reload() override;
    virtual TArray<FFFXEffectItemPtr> Build() const override;
    virtual TArray<FString> ExpandedAtStart() const override;
    virtual FString RowIdOf(const AActor& Actor) const override;

    virtual bool ShowsPlaying() const override { return true; }
    virtual FFFXEffectLiveChange ReadLive() override;
    virtual int32 Playing(const FFFXEffectItem& Effect) const override { return PlayingById.FindRef(Effect.Id); }
    virtual bool PlayedThisSession(const FFFXEffectItem& Effect) const override { return PlayedIds.Contains(Effect.Id); }

    virtual FText Summary() const override;
    virtual FText SummaryTooltip() const override;
    virtual bool HasProblem() const override { return !CatalogProblem.IsEmpty(); }

private:
    // Bot: Those of Entries in no room or battle map of the catalog, so no room row shows them.
    TArray<FFFXLevelEffectEntry> EntriesNoRowShows(const TArray<FFFXLevelEffectEntry>& Entries) const;

    // Bot: The rows a running entry of Definition in Level lights.
    TArray<FString> RowIdsOf(const FString& Level, uint64 Definition) const;

    FFFXLevelEffectCatalog Catalog;
    FString CatalogProblem;
    TMap<FString, int32> LevelIndexByName;
    TMap<uint64, TArray<FFFXLevelEffectEntry>> EntriesByDefinition;

    TMap<FString, int32> PlayingById;
    TSet<FString> PlayedIds;
};

#endif
