#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXEffectSection.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STreeView.h"

// Bot: One FFX Effects section as a searchable tree: each effect row picks its stand-in, rows FFX is playing light up,
// and the toggles narrow it to played or replaced rows.
class SFFXEffectTree : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXEffectTree) {}
        SLATE_ARGUMENT(TSharedPtr<IFFXEffectSection>, Section)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    // Bot: Reads FFX's live state, and rebuilds when that added rows or a row the Played toggle keeps, or when the
    // ReplacementMap changed (rows show rule names). The tab calls it every tick for every section, shown or not.
    void Update();

    // Bot: Selects the row an editor actor stands for, expanding its parents and clearing a search or toggle that
    // hides it. False when the actor stands for no row of this section.
    bool RevealRowOf(const AActor& Actor);

private:
    bool Reveal(const FString& Id);
    void Reload();
    void Rebuild();
    FFFXEffectItemPtr Filtered(const FFFXEffectItemPtr& Item, bool bParentMatches) const;
    bool MatchesText(const FFFXEffectItem& Item) const;
    bool PassesToggles(const FFFXEffectItem& Item) const;
    TSharedRef<ITableRow> MakeRow(FFFXEffectItemPtr Item, const TSharedRef<STableViewBase>& Owner);

    TSharedPtr<IFFXEffectSection> Section;
    FString Filter;
    bool bPlayedOnly = false;
    bool bReplacedOnly = false;
    uint32 FilteredRuleRevision = 0;
    TSet<FString> Expanded;
    TArray<FFFXEffectItemPtr> Roots;
    TSharedPtr<STreeView<FFFXEffectItemPtr>> Tree;
    TSharedPtr<class SSearchBox> SearchBox;
};

#endif
