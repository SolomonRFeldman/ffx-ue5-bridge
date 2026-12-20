#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "CharacterSource/FFXSourceCatalog.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STreeView.h"

// Bot: The FFX Actors tab: every dumped model by kind, searchable, with mount (on a skeleton profile) and
// replace (with a Blueprint) toggles. Double-clicking a mounted model shows its folder.
class SFFXSourceCatalog : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXSourceCatalog) {}
    SLATE_END_ARGS()

    // Bot: A kind group (Kind set, Children filled) or a model (Entry set).
    struct FItem
    {
        FString Kind;
        TOptional<FFFXCatalogEntry> Entry;
        TArray<TSharedPtr<FItem>> Children;
    };
    using FItemPtr = TSharedPtr<FItem>;

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    void Refresh();
    void Rebuild();
    bool Matches(const FFFXCatalogEntry& Entry) const;

    TSharedRef<ITableRow> MakeRow(FItemPtr Item, const TSharedRef<STableViewBase>& Owner);
    void OnDoubleClick(FItemPtr Item);
    FText Summary() const;

    TArray<FFFXCatalogEntry> Entries;
    TArray<FItemPtr> Groups;
    TSet<FString> CollapsedKinds;
    TSharedRef<FFFXCatalogReplacements> Replacements = MakeShared<FFFXCatalogReplacements>();

    FString Filter;
    bool bMountedOnly = false;
    bool bReplacedOnly = false;
    uint32 FilteredReplacementRevision = 0;
    TSharedPtr<STreeView<FItemPtr>> Tree;
};

#endif
