#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXBattleEffectCatalog.h"
#include "EffectCatalog/FFXBattleEffectRuleIndex.h"
#include "Effects/FFXBattleEffectChannel.h"
#include "Effects/FFXBattleEffectKey.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STreeView.h"

// Bot: The FFX Effects tab: every battle effect the mod's catalog knows, and every one seen playing, grouped as
// every model, each party member's weapon looks, monsters and battle common. Each effect row picks one stand-in,
// written as the ReplacementMap rule at that row's level, and shows the broader rule it inherits otherwise. Rows
// light up while FFX plays them.
class SFFXEffectCatalog : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXEffectCatalog) {}
    SLATE_END_ARGS()

    // Bot: A group, a model (Children are its effects) or an effect row (Key set). Key lights the row while FFX plays
    // it and names its rules; Keys are the rule keys it sets: its own, or every model's for an every-model row.
    // Broader is the model's Hit or Trail row when the number plays as one, whose rules spawn alongside.
    struct FItem
    {
        FString Id;
        FString Label;
        FString Detail;
        FString Tooltip;
        int32 Key = INDEX_NONE;
        TArray<int32> Keys;
        TOptional<int32> Broader;
        TArray<TSharedPtr<FItem>> Children;
    };
    using FItemPtr = TSharedPtr<FItem>;

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    void Reload();
    void Rebuild();
    TArray<FItemPtr> BuildAll() const;
    FItemPtr Filtered(const FItemPtr& Item, bool bParentMatches) const;
    bool MatchesText(const FItem& Item) const;
    bool PassesToggles(const FItem& Item) const;
    void ReadLive();

    TSharedRef<ITableRow> MakeRow(FItemPtr Item, const TSharedRef<STableViewBase>& Owner);
    FText Summary() const;
    FText SummaryTooltip() const;

    FFFXBattleEffectCatalog Catalog;
    FString CatalogProblem;
    FFFXSeenBattleEffects Seen;
    TSharedRef<FFFXBattleEffectRuleIndex> Rules = MakeShared<FFFXBattleEffectRuleIndex>();

    FFXBattleEffectChannel Channel;
    TArray<FFFXBattleEffect> Live;
    TArray<FFFXBattleEffectCharacter> LiveCharacters;
    TSharedRef<TMap<int32, int32>> PlayingByKey = MakeShared<TMap<int32, int32>>();
    TSet<int32> PlayedThisSession;

    FString Filter;
    bool bPlayedOnly = false;
    bool bReplacedOnly = false;
    uint32 FilteredRuleRevision = 0;
    TSet<FString> Expanded;
    TArray<FItemPtr> Roots;
    TSharedPtr<STreeView<FItemPtr>> Tree;
};

#endif
