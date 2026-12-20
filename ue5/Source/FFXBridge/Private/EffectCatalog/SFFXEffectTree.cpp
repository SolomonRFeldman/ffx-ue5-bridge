#include "EffectCatalog/SFFXEffectTree.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXStandInMenu.h"
#include "Engine/Engine.h"
#include "Mods/SFFXAuthoringRootPicker.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SExpanderArrow.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"

namespace
{
    const FName EffectColumn(TEXT("Effect"));
    const FName DetailColumn(TEXT("Detail"));
    const FName PlayingColumn(TEXT("Playing"));
    const FName StandInColumn(TEXT("StandIn"));

    const FLinearColor PlayingColor(0.3f, 1.0f, 0.4f);

    ECheckBoxState EffectTreeCheckState(bool bChecked) { return bChecked ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; }

    uint32 RuleRevision() { return UFFXReplacementSubsystem::Get().GetAuthoringRevision(); }

    // Bot: The rows from a root down to the row with Id; an Id is its parent's Id, a slash, then its own part.
    bool PathTo(const TArray<FFFXEffectItemPtr>& Items, const FString& Id, TArray<FFFXEffectItemPtr>& Path)
    {
        for (const FFFXEffectItemPtr& Item : Items)
        {
            const bool bIsRow = Item->Id.Equals(Id, ESearchCase::IgnoreCase);
            if (!bIsRow && !Id.StartsWith(Item->Id + TEXT("/"))) continue;

            Path.Add(Item);
            if (bIsRow || PathTo(Item->Children, Id, Path)) return true;
            Path.Pop();
        }
        return false;
    }

    class SEffectRow : public SMultiColumnTableRow<FFFXEffectItemPtr>
    {
    public:
        SLATE_BEGIN_ARGS(SEffectRow) {}
            SLATE_ARGUMENT(FFFXEffectItemPtr, Item)
            SLATE_ARGUMENT(TSharedPtr<IFFXEffectSection>, Section)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& Owner)
        {
            Item = InArgs._Item;
            Section = InArgs._Section;
            FSuperRowType::Construct(FSuperRowType::FArguments(), Owner);
        }

        virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
        {
            if (Column == EffectColumn)
            {
                return SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth()[ SNew(SExpanderArrow, SharedThis(this)) ]
                    + SHorizontalBox::Slot().VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                            .Font(Item->bHeading ? FAppStyle::GetFontStyle("BoldFont") : FAppStyle::GetFontStyle("NormalFont"))
                            .Text(FText::FromString(Item->bHeading ? FString::Printf(TEXT("%s · %d"), *Item->Label, Item->Children.Num()) : Item->Label))
                            .ColorAndOpacity_Lambda([this] { return Playing() > 0 ? FSlateColor(PlayingColor) : FSlateColor::UseForeground(); })
                    ];
            }
            if (Column == DetailColumn)
            {
                return SNew(STextBlock)
                    .Text(FText::FromString(Item->Detail))
                    .ToolTipText(FText::FromString(Item->Tooltip.IsEmpty() ? Item->Detail : Item->Tooltip))
                    .OverflowPolicy(ETextOverflowPolicy::Ellipsis);
            }
            if (Column == PlayingColumn)
            {
                return SNew(STextBlock)
                    .Text_Lambda([this] { const int32 Count = Playing(); return Count > 0 ? FText::FromString(FString::Printf(TEXT("▶ %d"), Count)) : FText(); })
                    .ColorAndOpacity(PlayingColor);
            }
            if (Column == StandInColumn && Item->IsEffect()) return StandInPicker(Item->StandIn.ToSharedRef());
            return SNullWidget::NullWidget;
        }

    private:
        // Bot: Effects of this row playing now; a grouping row counts its effect rows'.
        int32 Playing() const
        {
            if (Item->IsEffect()) return Section->Playing(*Item);

            int32 Count = 0;
            for (const FFFXEffectItemPtr& Child : Item->Children)
            {
                if (Child->IsEffect()) Count += Section->Playing(*Child);
            }
            return Count;
        }

        static TSharedRef<SWidget> StandInPicker(TSharedRef<IFFXStandInTarget> Target)
        {
            return SNew(SComboButton)
                .ToolTipText(INVTEXT("What UE5 shows instead of FFX's effect at this row: every stand-in ticked spawns."))
                .ButtonContent()
                [
                    SNew(STextBlock)
                        .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                        .Text_Lambda([Target]
                        {
                            const FString Own = Target->OwnRules().IsEmpty() ? Target->InheritedLabel().ToString() : Target->Describe();
                            const FString InGame = Target->InGame();
                            return FText::FromString(InGame.IsEmpty() ? Own : FString::Printf(TEXT("%s · %s"), *Own, *InGame));
                        })
                        .ColorAndOpacity_Lambda([Target] { return Target->OwnRules().IsEmpty() ? FSlateColor::UseSubduedForeground() : FSlateColor::UseForeground(); })
                ]
                .OnGetMenuContent_Lambda([Target] { return FFXStandInMenu::Make(Target); });
        }

        FFFXEffectItemPtr Item;
        TSharedPtr<IFFXEffectSection> Section;
    };
}

void SFFXEffectTree::Construct(const FArguments& InArgs)
{
    Section = InArgs._Section;
    Expanded.Append(Section->ExpandedAtStart());

    const TSharedRef<SHeaderRow> Header = SNew(SHeaderRow)
        + SHeaderRow::Column(EffectColumn).DefaultLabel(INVTEXT("Effect")).FillWidth(0.25f)
        + SHeaderRow::Column(DetailColumn).DefaultLabel(Section->DetailHeader()).FillWidth(0.35f);
    if (Section->ShowsPlaying()) Header->AddColumn(SHeaderRow::Column(PlayingColumn).DefaultLabel(INVTEXT("Playing")).FixedWidth(64.0f));
    Header->AddColumn(SHeaderRow::Column(StandInColumn).DefaultLabel(INVTEXT("Stand-in")).FillWidth(0.4f));

    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(4.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f).VAlign(VAlign_Center)
            [
                SNew(SFFXAuthoringRootPicker)
            ]
            + SHorizontalBox::Slot().FillWidth(1.0f)
            [
                SAssignNew(SearchBox, SSearchBox)
                    .HintText(Section->SearchHint())
                    .OnTextChanged_Lambda([this](const FText& Text) { Filter = Text.ToString(); Rebuild(); })
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f).VAlign(VAlign_Center)
            [
                SNew(SCheckBox)
                    .Visibility(Section->ShowsPlaying() ? EVisibility::Visible : EVisibility::Collapsed)
                    .ToolTipText(INVTEXT("Only effects FFX has played since this tab opened."))
                    .IsChecked_Lambda([this] { return EffectTreeCheckState(bPlayedOnly); })
                    .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bPlayedOnly = State == ECheckBoxState::Checked; Rebuild(); })
                    [ SNew(STextBlock).Text(INVTEXT("Played")) ]
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f).VAlign(VAlign_Center)
            [
                SNew(SCheckBox)
                    .ToolTipText(INVTEXT("Only effects with a stand-in of their own."))
                    .IsChecked_Lambda([this] { return EffectTreeCheckState(bReplacedOnly); })
                    .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bReplacedOnly = State == ECheckBoxState::Checked; Rebuild(); })
                    [ SNew(STextBlock).Text(INVTEXT("Replaced")) ]
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SButton)
                    .Text(INVTEXT("Refresh"))
                    .ToolTipText(INVTEXT("Reload the catalog from the last Dump FFX."))
                    .OnClicked_Lambda([this] { Reload(); return FReply::Handled(); })
            ]
        ]
        + SVerticalBox::Slot().FillHeight(1.0f)
        [
            SAssignNew(Tree, STreeView<FFFXEffectItemPtr>)
                .TreeItemsSource(&Roots)
                .SelectionMode(ESelectionMode::Single)
                .OnGenerateRow(this, &SFFXEffectTree::MakeRow)
                .OnGetChildren_Lambda([](FFFXEffectItemPtr Item, TArray<FFFXEffectItemPtr>& Out) { Out = Item->Children; })
                .OnExpansionChanged_Lambda([this](FFFXEffectItemPtr Item, bool bExpanded)
                {
                    if (bExpanded) Expanded.Add(Item->Id);
                    else           Expanded.Remove(Item->Id);
                })
                .HeaderRow(Header)
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(6.0f, 4.0f)
        [
            SNew(STextBlock)
                .Text_Lambda([this] { return Section->Summary(); })
                .ToolTipText_Lambda([this] { return Section->SummaryTooltip(); })
                .ColorAndOpacity_Lambda([this] { return Section->HasProblem() ? FSlateColor(FLinearColor(1.0f, 0.4f, 0.3f)) : FSlateColor::UseForeground(); })
        ]
    ];

    Reload();
}

void SFFXEffectTree::Update()
{
    const FFFXEffectLiveChange Change = Section->ReadLive();
    if (Change.bRowsAdded || (bPlayedOnly && Change.bNewlyPlayed) || RuleRevision() != FilteredRuleRevision) Rebuild();
}

bool SFFXEffectTree::RevealRowOf(const AActor& Actor)
{
    const FString Id = Section->RowIdOf(Actor);
    if (Id.IsEmpty()) return false;
    if (Reveal(Id)) return true;

    UE_LOG(LogTemp, Warning, TEXT("[effect-catalog] %s stands for row %s, which the catalog doesn't have; run Dump FFX again."), *Actor.GetActorLabel(), *Id);
    return false;
}

bool SFFXEffectTree::Reveal(const FString& Id)
{
    TArray<FFFXEffectItemPtr> Path;
    if (!PathTo(Roots, Id, Path))
    {
        Filter.Reset();
        bPlayedOnly = false;
        bReplacedOnly = false;
        SearchBox->SetText(FText::GetEmpty());
        Rebuild();
        if (!PathTo(Roots, Id, Path)) return false;
    }

    for (int32 Parent = 0; Parent < Path.Num() - 1; ++Parent)
    {
        Expanded.Add(Path[Parent]->Id);
        Tree->SetItemExpansion(Path[Parent], true);
    }
    Tree->SetSelection(Path.Last());
    Tree->RequestScrollIntoView(Path.Last());
    return true;
}

void SFFXEffectTree::Reload()
{
    Section->Reload();
    Rebuild();
}

bool SFFXEffectTree::MatchesText(const FFFXEffectItem& Item) const
{
    return Item.Label.Contains(Filter) || Item.Detail.Contains(Filter) || Item.Tooltip.Contains(Filter);
}

bool SFFXEffectTree::PassesToggles(const FFFXEffectItem& Item) const
{
    if (bReplacedOnly && Item.StandIn->OwnRules().IsEmpty()) return false;
    if (bPlayedOnly && !Section->PlayedThisSession(Item)) return false;
    return true;
}

// Bot: A copy of Item with the children that pass; an effect row passes the toggles and the search, which a row
// above it also satisfies. Null when nothing under it passes.
FFFXEffectItemPtr SFFXEffectTree::Filtered(const FFFXEffectItemPtr& Item, bool bParentMatches) const
{
    const bool bMatches = bParentMatches || Filter.IsEmpty() || MatchesText(*Item);
    if (Item->IsEffect()) return bMatches && PassesToggles(*Item) ? Item : nullptr;

    FFFXEffectItemPtr Copy = MakeShared<FFFXEffectItem>(*Item);
    Copy->Children.Reset();
    for (const FFFXEffectItemPtr& Child : Item->Children)
    {
        if (FFFXEffectItemPtr Kept = Filtered(Child, bMatches)) Copy->Children.Add(Kept);
    }
    return Copy->Children.IsEmpty() ? nullptr : Copy;
}

void SFFXEffectTree::Rebuild()
{
    FilteredRuleRevision = RuleRevision();
    Roots.Reset();
    for (const FFFXEffectItemPtr& Root : Section->Build())
    {
        if (FFFXEffectItemPtr Kept = Filtered(Root, false)) Roots.Add(Kept);
    }

    // Bot: A search or toggle opens everything it leaves; otherwise rows keep the expansion the user chose.
    const bool bNarrowed = !Filter.IsEmpty() || bPlayedOnly || bReplacedOnly;
    TFunction<void(const FFFXEffectItemPtr&)> Expand = [&](const FFFXEffectItemPtr& Item)
    {
        Tree->SetItemExpansion(Item, bNarrowed || Expanded.Contains(Item->Id));
        for (const FFFXEffectItemPtr& Child : Item->Children) Expand(Child);
    };
    for (const FFFXEffectItemPtr& Root : Roots) Expand(Root);
    Tree->RequestTreeRefresh();
}

TSharedRef<ITableRow> SFFXEffectTree::MakeRow(FFFXEffectItemPtr Item, const TSharedRef<STableViewBase>& Owner)
{
    return SNew(SEffectRow, Owner).Item(Item).Section(Section);
}

#endif
