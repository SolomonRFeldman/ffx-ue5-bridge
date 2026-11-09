#include "EffectCatalog/SFFXEffectCatalog.h"

#if WITH_EDITOR

#include "ActorReplacement/FFXModelPath.h"
#include "EffectCatalog/FFXStandInMenu.h"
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
    using FItem    = SFFXEffectCatalog::FItem;
    using FItemPtr = SFFXEffectCatalog::FItemPtr;
    namespace EffectKey = FFXBattleEffectKey;

    using FPlayingByKey = TMap<int32, int32>;

    const FName EffectColumn(TEXT("Effect"));
    const FName DetailColumn(TEXT("Detail"));
    const FName PlayingColumn(TEXT("Playing"));
    const FName StandInColumn(TEXT("StandIn"));

    const FString EveryModelGroup   = TEXT("Every model");
    const FString SeenGroup         = TEXT("Seen in battle");
    const FString BattleCommonGroup = TEXT("Battle common");
    const TCHAR*  SeenDetail        = TEXT("Seen in battle");
    const TCHAR*  PerTargetDetail   = TEXT("A copy on each target");

    // Bot: Groups in this order; the mod names weapon groups by owner, then "Other weapons", "Aeons" and "Monsters".
    const TCHAR* GroupOrder[] = {
        TEXT("Every model"), TEXT("Tidus"), TEXT("Yuna"), TEXT("Auron"), TEXT("Kimahri"), TEXT("Wakka"), TEXT("Lulu"),
        TEXT("Rikku"), TEXT("Other weapons"), TEXT("Aeons"), TEXT("Monsters"), TEXT("Seen in battle"), TEXT("Battle common"),
    };

    constexpr uint16 WeaponKind = 4;

    ECheckBoxState CheckState(bool bChecked) { return bChecked ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; }

    FString RoleLabel(EFFXBattleEffectRole Role) { return UEnum::GetDisplayValueAsText(Role).ToString(); }

    FItemPtr MakeGroup(const FString& Label)
    {
        FItemPtr Group = MakeShared<FItem>();
        Group->Id = Label;
        Group->Label = Label;
        return Group;
    }

    FItemPtr MakeEffect(const FString& ParentId, const FString& Label, const FString& Detail, int32 RowKey, TArray<int32> Keys,
                        TOptional<int32> Broader = {})
    {
        FItemPtr Effect = MakeShared<FItem>();
        Effect->Id = ParentId + TEXT("/") + Label;
        Effect->Label = Label;
        Effect->Detail = Detail;
        Effect->Key = RowKey;
        Effect->Keys = MoveTemp(Keys);
        Effect->Broader = Broader;
        return Effect;
    }

    // Bot: One number of a model, from the catalog or seen playing: a hit when either says so.
    struct FModelNumber
    {
        EFFXBattleEffectRole Role = EFFXBattleEffectRole::Number;
        TArray<FString> Details;
        TSet<FString> PlayedBy;
    };

    struct FModelRows
    {
        FString Group;
        TArray<FString> Names;
        TSet<EFFXBattleEffectRole> Roles;
        TSortedMap<int32, FModelNumber> Numbers;
    };

    FItemPtr MakeModel(uint16 ModelId, const FModelRows& Rows)
    {
        FItemPtr Model = MakeShared<FItem>();
        Model->Id = FString::Printf(TEXT("model/%04X"), ModelId);
        Model->Label = EffectKey::DescribeSource(ModelId);
        Model->Detail = FString::Join(Rows.Names, TEXT(", "));
        Model->Tooltip = Model->Detail;

        for (const EFFXBattleEffectRole Role : { EFFXBattleEffectRole::Hit, EFFXBattleEffectRole::Trail })
        {
            if (!Rows.Roles.Contains(Role)) continue;
            const int32 Key = EffectKey::Pack(ModelId, Role, 0);
            Model->Children.Add(MakeEffect(Model->Id, RoleLabel(Role), FString::Printf(TEXT("Whatever number it plays as its %s"), *RoleLabel(Role).ToLower()),
                                           Key, { Key }));
        }
        for (const TPair<int32, FModelNumber>& Number : Rows.Numbers)
        {
            const EFFXBattleEffectRole Role = Number.Value.Role;
            const FString Label = Role == EFFXBattleEffectRole::Number ? FString::Printf(TEXT("effNo %d"), Number.Key)
                                                                       : FString::Printf(TEXT("effNo %d (%s)"), Number.Key, *RoleLabel(Role).ToLower());
            const int32 Key = EffectKey::Pack(ModelId, EFFXBattleEffectRole::Number, Number.Key);
            const TOptional<int32> Broader = Role == EFFXBattleEffectRole::Number ? TOptional<int32>() : EffectKey::Pack(ModelId, Role, 0);
            FItemPtr Effect = MakeEffect(Model->Id, Label, FString::Join(Number.Value.Details, TEXT("; ")), Key, { Key }, Broader);
            TArray<FString> PlayedBy = Number.Value.PlayedBy.Array();
            PlayedBy.Sort();
            if (!PlayedBy.IsEmpty()) Effect->Tooltip = TEXT("Played by ") + FString::Join(PlayedBy, TEXT(", "));
            Model->Children.Add(Effect);
        }
        return Model;
    }

    int32 GroupRank(const FString& Group)
    {
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(GroupOrder); ++Index)
        {
            if (Group == GroupOrder[Index]) return Index;
        }
        return UE_ARRAY_COUNT(GroupOrder);
    }

    class SEffectRow : public SMultiColumnTableRow<FItemPtr>
    {
    public:
        SLATE_BEGIN_ARGS(SEffectRow) {}
            SLATE_ARGUMENT(FItemPtr, Item)
            SLATE_ARGUMENT(TSharedPtr<FFFXBattleEffectRuleIndex>, Rules)
            SLATE_ARGUMENT(TSharedPtr<FPlayingByKey>, PlayingByKey)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& Owner)
        {
            Item = InArgs._Item;
            Rules = InArgs._Rules;
            PlayingByKey = InArgs._PlayingByKey;
            FSuperRowType::Construct(FSuperRowType::FArguments(), Owner);
        }

        virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
        {
            if (Column == EffectColumn)
            {
                const bool bGroup = Item->Key == INDEX_NONE && !Item->Id.StartsWith(TEXT("model/"));
                return SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth()[ SNew(SExpanderArrow, SharedThis(this)) ]
                    + SHorizontalBox::Slot().VAlign(VAlign_Center)
                    [
                        SNew(STextBlock)
                            .Font(bGroup ? FAppStyle::GetFontStyle("BoldFont") : FAppStyle::GetFontStyle("NormalFont"))
                            .Text(FText::FromString(bGroup ? FString::Printf(TEXT("%s · %d"), *Item->Label, Item->Children.Num()) : Item->Label))
                            .ColorAndOpacity_Lambda([this] { return Playing() > 0 ? FSlateColor(FLinearColor(0.3f, 1.0f, 0.4f)) : FSlateColor::UseForeground(); })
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
                    .ColorAndOpacity(FLinearColor(0.3f, 1.0f, 0.4f));
            }
            if (Column == StandInColumn && Item->Key != INDEX_NONE) return StandInPicker();
            return SNullWidget::NullWidget;
        }

    private:
        // Bot: Effects of this row playing now; a model counts its rows'.
        int32 Playing() const
        {
            if (Item->Key != INDEX_NONE) return PlayingByKey->FindRef(Item->Key);

            int32 Count = 0;
            for (const FItemPtr& Child : Item->Children)
            {
                if (Child->Key != INDEX_NONE) Count += PlayingByKey->FindRef(Child->Key);
            }
            return Count;
        }

        TSharedRef<SWidget> StandInPicker()
        {
            const TSharedPtr<FFFXBattleEffectRuleIndex> Index = Rules;
            const FItemPtr Row = Item;
            return SNew(SComboButton)
                .ToolTipText(INVTEXT("What UE5 shows instead of FFX's effect, as rules at this row: every stand-in ticked spawns."))
                .ButtonContent()
                [
                    SNew(STextBlock)
                        .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                        .Text_Lambda([Index, Row] { return StandInLabel(*Index, *Row); })
                        .ColorAndOpacity_Lambda([Index, Row] { return Index->Listing(Row->Keys).IsEmpty() ? FSlateColor::UseSubduedForeground() : FSlateColor::UseForeground(); })
                ]
                .OnGetMenuContent_Lambda([Index, Row] { return FFXStandInMenu::Make(Row->Keys, EffectKey::DescribeRuleKey(Row->Key), Index.ToSharedRef()); });
        }

        // Bot: The row's own rules, then the enabled rules of its broader row, which spawn alongside them.
        static FText StandInLabel(const FFFXBattleEffectRuleIndex& Index, const FItem& Row)
        {
            using FRule = FFFXBattleEffectRuleIndex::FRule;

            TArray<FString> Parts;
            const TArray<const FRule*> Own = Index.Listing(Row.Keys);
            if (!Own.IsEmpty()) Parts.Add(DescribeOwn(Own, Row.Keys));
            if (Row.Broader)
            {
                TArray<FRule> Covering;
                for (const FRule* Rule : Index.Listing({ *Row.Broader }))
                {
                    if (Rule->bEnabled) Covering.Add(*Rule);
                }
                if (!Covering.IsEmpty()) Parts.Add(FString::Printf(TEXT("%s, from %s"), *FFFXBattleEffectRuleIndex::Describe(Covering), *EffectKey::DescribeRuleKey(*Row.Broader)));
            }
            if (Parts.IsEmpty()) return INVTEXT("FFX's effect");

            const FString Label = FString::Join(Parts, TEXT(" · "));
            return FText::FromString(Own.IsEmpty() ? TEXT("↳ ") + Label : Label);
        }

        // Bot: "X + Y" when each rule lists all of Keys, else "X at 3 models · FFX's at 2 models".
        static FString DescribeOwn(const TArray<const FFFXBattleEffectRuleIndex::FRule*>& Own, const TArray<int32>& Keys)
        {
            using FRule = FFFXBattleEffectRuleIndex::FRule;

            const auto Held = [&Keys](const FRule& Rule) { return Keys.FilterByPredicate([&Rule](int32 Key) { return Rule.Keys.Contains(Key); }).Num(); };
            const auto Models = [](int32 Count) { return FString::Printf(TEXT("%d %s"), Count, Count == 1 ? TEXT("model") : TEXT("models")); };
            if (!Own.ContainsByPredicate([&](const FRule* Rule) { return Held(*Rule) < Keys.Num(); }))
            {
                TArray<FRule> Rules;
                for (const FRule* Rule : Own) Rules.Add(*Rule);
                return FFFXBattleEffectRuleIndex::Describe(Rules);
            }

            TArray<FString> Parts;
            for (const FRule* Rule : Own) Parts.Add(FString::Printf(TEXT("%s at %s"), *FFFXBattleEffectRuleIndex::Describe({ *Rule }), *Models(Held(*Rule))));
            const int32 Listed = Keys.FilterByPredicate([&Own](int32 Key) { return Own.ContainsByPredicate([Key](const FRule* Rule) { return Rule->Keys.Contains(Key); }); }).Num();
            if (Listed < Keys.Num()) Parts.Add(FString::Printf(TEXT("FFX's at %s"), *Models(Keys.Num() - Listed)));
            return FString::Join(Parts, TEXT(" · "));
        }

        FItemPtr Item;
        TSharedPtr<FFFXBattleEffectRuleIndex> Rules;
        TSharedPtr<FPlayingByKey> PlayingByKey;
    };
}

void SFFXEffectCatalog::Construct(const FArguments& InArgs)
{
    Expanded.Add(EveryModelGroup);

    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(4.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f)
            [
                SNew(SSearchBox)
                    .HintText(INVTEXT("Search effects, models or names, e.g. Caladbolg, m117, Poison"))
                    .OnTextChanged_Lambda([this](const FText& Text) { Filter = Text.ToString(); Rebuild(); })
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f).VAlign(VAlign_Center)
            [
                SNew(SCheckBox)
                    .ToolTipText(INVTEXT("Only effects FFX has played since this tab opened."))
                    .IsChecked_Lambda([this] { return CheckState(bPlayedOnly); })
                    .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bPlayedOnly = State == ECheckBoxState::Checked; Rebuild(); })
                    [ SNew(STextBlock).Text(INVTEXT("Played")) ]
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f).VAlign(VAlign_Center)
            [
                SNew(SCheckBox)
                    .ToolTipText(INVTEXT("Only effects with a rule of their own."))
                    .IsChecked_Lambda([this] { return CheckState(bReplacedOnly); })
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
            SAssignNew(Tree, STreeView<FItemPtr>)
                .TreeItemsSource(&Roots)
                .SelectionMode(ESelectionMode::Single)
                .OnGenerateRow(this, &SFFXEffectCatalog::MakeRow)
                .OnGetChildren_Lambda([](FItemPtr Item, TArray<FItemPtr>& Out) { Out = Item->Children; })
                .OnExpansionChanged_Lambda([this](FItemPtr Item, bool bExpanded)
                {
                    if (bExpanded) Expanded.Add(Item->Id);
                    else           Expanded.Remove(Item->Id);
                })
                .HeaderRow
                (
                    SNew(SHeaderRow)
                    + SHeaderRow::Column(EffectColumn).DefaultLabel(INVTEXT("Effect")).FillWidth(0.25f)
                    + SHeaderRow::Column(DetailColumn).DefaultLabel(INVTEXT("FFX's names")).FillWidth(0.35f)
                    + SHeaderRow::Column(PlayingColumn).DefaultLabel(INVTEXT("Playing")).FixedWidth(64.0f)
                    + SHeaderRow::Column(StandInColumn).DefaultLabel(INVTEXT("Stand-in")).FillWidth(0.4f)
                )
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(6.0f, 4.0f)
        [
            SNew(STextBlock)
                .Text_Lambda([this] { return Summary(); })
                .ToolTipText_Lambda([this] { return SummaryTooltip(); })
                .ColorAndOpacity_Lambda([this] { return CatalogProblem.IsEmpty() ? FSlateColor::UseForeground() : FSlateColor(FLinearColor(1.0f, 0.4f, 0.3f)); })
        ]
    ];

    Rules->Update();
    Reload();
}

void SFFXEffectCatalog::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    Rules->Update();
    ReadLive();
    if (bReplacedOnly && Rules->GetRevision() != FilteredRuleRevision) Rebuild();
}

void SFFXEffectCatalog::Reload()
{
    CatalogProblem.Reset();
    if (!FFFXBattleEffectCatalog::Load(Catalog, CatalogProblem))
    {
        UE_LOG(LogTemp, Warning, TEXT("[effect-catalog] %s"), *CatalogProblem);
    }
    Seen.Load();
    Rebuild();
}

void SFFXEffectCatalog::ReadLive()
{
    PlayingByKey->Reset();
    if (!Channel.TryRead(Live, LiveCharacters)) return;

    bool bStructureChanged = false;
    for (const FFFXBattleEffect& Effect : Live)
    {
        bStructureChanged |= Seen.Add(EffectKey::Pack(Effect.Source, Effect.Role, Effect.EffNo));

        TSet<int32> Keys;
        for (const int32 RuleKey : EffectKey::RuleKeysOf(Effect.Source, Effect.Role, Effect.EffNo))
        {
            Keys.Add(RuleKey);
            Keys.Add(EffectKey::EveryModelRowOf(RuleKey));
        }
        for (const int32 RuleKey : Keys)
        {
            ++PlayingByKey->FindOrAdd(RuleKey);
            bool bAlreadyPlayed = false;
            PlayedThisSession.Add(RuleKey, &bAlreadyPlayed);
            bStructureChanged |= bPlayedOnly && !bAlreadyPlayed;
        }
    }
    if (bStructureChanged) Rebuild();
}

TArray<FItemPtr> SFFXEffectCatalog::BuildAll() const
{
    TArray<FItemPtr> Groups;
    auto GroupNamed = [&Groups](const FString& Label) -> FItemPtr
    {
        const FItemPtr* Found = Groups.FindByPredicate([&Label](const FItemPtr& Group) { return Group->Label == Label; });
        return Found ? *Found : Groups.Add_GetRef(MakeGroup(Label));
    };

    const FItemPtr Every = GroupNamed(EveryModelGroup);

    TSortedMap<uint16, FModelRows> Models;
    for (const FFFXCatalogEffectModel& Model : Catalog.Models)
    {
        FModelRows& Rows = Models.FindOrAdd(Model.ModelId);
        Rows.Group = Model.Group;
        Rows.Names = Model.Names;
        Rows.Roles.Add(EFFXBattleEffectRole::Hit);
        if (Model.ModelId >> 12 == WeaponKind) Rows.Roles.Add(EFFXBattleEffectRole::Trail);
        for (const FFFXCatalogBattleEffect& Effect : Model.Effects)
        {
            FModelNumber& Number = Rows.Numbers.FindOrAdd(Effect.EffNo);
            if (Effect.Role != EFFXBattleEffectRole::Number) Number.Role = Effect.Role;
            Number.Details.AddUnique(Effect.Name);
            if (Effect.bDrawsPerTarget) Number.Details.AddUnique(PerTargetDetail);
            Number.PlayedBy.Append(Effect.PlayedBy);
        }
    }

    TSortedMap<int32, TArray<FString>> Common;
    for (const FFFXCatalogCommonEffect& Effect : Catalog.BattleCommon)
    {
        TArray<FString>& Names = Common.Add(Effect.EffNo, Effect.Names);
        if (Effect.bDrawsPerTarget) Names.Add(PerTargetDetail);
    }

    for (const int32 Identity : Seen.Get())
    {
        const uint16 Source = EffectKey::SourceOf(Identity);
        const EFFXBattleEffectRole Role = EffectKey::RoleOf(Identity);
        const int32 EffNo = EffectKey::EffNoOf(Identity);
        if (Source == EffectKey::BattleCommon)
        {
            if (!Common.Contains(EffNo)) Common.Add(EffNo, { SeenDetail });
            continue;
        }

        FModelRows& Rows = Models.FindOrAdd(Source);
        if (Rows.Group.IsEmpty()) Rows.Group = SeenGroup;
        if (Role != EFFXBattleEffectRole::Number) Rows.Roles.Add(Role);

        FModelNumber& Number = Rows.Numbers.FindOrAdd(EffNo);
        if (Role != EFFXBattleEffectRole::Number) Number.Role = Role;
        if (Number.Details.IsEmpty()) Number.Details.Add(SeenDetail);
    }

    // Bot: An every-model row lists the key on every model with a row for it.
    for (const FFFXCatalogBattleEffect& Effect : Catalog.EveryModel)
    {
        const bool bRole = Effect.Role != EFFXBattleEffectRole::Number;
        TArray<int32> Keys;
        for (const TPair<uint16, FModelRows>& Model : Models)
        {
            const bool bHasRow = bRole ? Model.Value.Roles.Contains(Effect.Role) : Model.Value.Numbers.Contains(Effect.EffNo);
            if (bHasRow) Keys.Add(EffectKey::Pack(Model.Key, Effect.Role, bRole ? 0 : Effect.EffNo));
        }
        if (Keys.IsEmpty()) continue;

        const FString Detail = FString::Printf(TEXT("%s · %d models"), *Effect.Name, Keys.Num());
        const int32 RowKey = EffectKey::EveryModelRowOf(Keys[0]);
        Every->Children.Add(MakeEffect(Every->Id, bRole ? RoleLabel(Effect.Role) : FString::Printf(TEXT("effNo %d"), Effect.EffNo), Detail,
                                       RowKey, MoveTemp(Keys)));
    }

    for (const TPair<uint16, FModelRows>& Model : Models) GroupNamed(Model.Value.Group)->Children.Add(MakeModel(Model.Key, Model.Value));

    const FItemPtr BattleCommon = GroupNamed(BattleCommonGroup);
    for (const TPair<int32, TArray<FString>>& Effect : Common)
    {
        const int32 OwnKey = EffectKey::Pack(EffectKey::BattleCommon, EFFXBattleEffectRole::Number, Effect.Key);
        BattleCommon->Children.Add(MakeEffect(BattleCommon->Id, FString::Printf(TEXT("effNo %d (0x%02X)"), Effect.Key, Effect.Key),
                                              FString::Join(Effect.Value, TEXT("; ")), OwnKey, { OwnKey }));
    }

    Groups.StableSort([](const FItemPtr& A, const FItemPtr& B) { return GroupRank(A->Label) < GroupRank(B->Label); });
    return Groups;
}

bool SFFXEffectCatalog::MatchesText(const FItem& Item) const
{
    return Item.Label.Contains(Filter) || Item.Detail.Contains(Filter) || Item.Tooltip.Contains(Filter);
}

bool SFFXEffectCatalog::PassesToggles(const FItem& Item) const
{
    if (bReplacedOnly && Rules->Listing(Item.Keys).IsEmpty()) return false;
    if (bPlayedOnly && !PlayedThisSession.Contains(Item.Key)) return false;
    return true;
}

// Bot: A copy of Item with the children that pass; an effect row passes the toggles and the search, which its
// model's or group's text also satisfies. Null when nothing under it passes.
SFFXEffectCatalog::FItemPtr SFFXEffectCatalog::Filtered(const FItemPtr& Item, bool bParentMatches) const
{
    const bool bMatches = bParentMatches || Filter.IsEmpty() || MatchesText(*Item);
    if (Item->Key != INDEX_NONE) return bMatches && PassesToggles(*Item) ? Item : nullptr;

    FItemPtr Copy = MakeShared<FItem>(*Item);
    Copy->Children.Reset();
    for (const FItemPtr& Child : Item->Children)
    {
        if (FItemPtr Kept = Filtered(Child, bMatches)) Copy->Children.Add(Kept);
    }
    return Copy->Children.IsEmpty() ? nullptr : Copy;
}

void SFFXEffectCatalog::Rebuild()
{
    FilteredRuleRevision = Rules->GetRevision();
    Roots.Reset();
    for (const FItemPtr& Group : BuildAll())
    {
        if (FItemPtr Kept = Filtered(Group, false)) Roots.Add(Kept);
    }

    // Bot: A search or toggle opens everything it leaves; otherwise groups keep the expansion the user chose.
    const bool bNarrowed = !Filter.IsEmpty() || bPlayedOnly || bReplacedOnly;
    TFunction<void(const FItemPtr&)> Expand = [&](const FItemPtr& Item)
    {
        Tree->SetItemExpansion(Item, bNarrowed || Expanded.Contains(Item->Id));
        for (const FItemPtr& Child : Item->Children) Expand(Child);
    };
    for (const FItemPtr& Root : Roots) Expand(Root);
    Tree->RequestTreeRefresh();
}

TSharedRef<ITableRow> SFFXEffectCatalog::MakeRow(FItemPtr Item, const TSharedRef<STableViewBase>& Owner)
{
    return SNew(SEffectRow, Owner).Item(Item).Rules(Rules).PlayingByKey(PlayingByKey);
}

FText SFFXEffectCatalog::Summary() const
{
    if (!CatalogProblem.IsEmpty()) return FText::FromString(CatalogProblem);
    return FText::FromString(FString::Printf(TEXT("%d models · %d battle common numbers · %d seen in battle · %d rule keys%s"),
                                             Catalog.Models.Num(), Catalog.BattleCommon.Num(), Seen.Get().Num(), Rules->NumKeys(),
                                             Catalog.Unresolved.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" · %d unresolved"), Catalog.Unresolved.Num())));
}

FText SFFXEffectCatalog::SummaryTooltip() const
{
    if (Catalog.Unresolved.IsEmpty())
    {
        return INVTEXT("Rows light up while FFX plays them. An Every model row sets every model's at once; a model's Hit or Trail row covers the numbers it plays as one.");
    }
    return FText::FromString(TEXT("What the catalog scan found but could not read:\n") + FString::Join(Catalog.Unresolved, TEXT("\n")));
}

#endif
