#include "CharacterSource/SFFXSourceCatalog.h"

#if WITH_EDITOR

#include "ActorReplacement/FFXModelPath.h"
#include "Algo/Count.h"
#include "Algo/IndexOf.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterSource/FFXReplacedByMenu.h"
#include "CharacterSource/FFXSourceLibrary.h"
#include "ContentBrowserModule.h"
#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "IContentBrowserSingleton.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SExpanderArrow.h"
#include "Widgets/Views/SHeaderRow.h"
#include "Widgets/Views/STableRow.h"

namespace
{
    const FName ModelColumn(TEXT("Model"));
    const FName AnimationsColumn(TEXT("Animations"));
    const FName MountedColumn(TEXT("Mounted"));
    const FName ReplacedColumn(TEXT("Replaced"));

    FString KindLabel(const FString& Kind)
    {
        for (const FFXModelPath::FKind& Known : FFXModelPath::Kinds)
        {
            if (Kind == Known.Folder) return FString::Printf(TEXT("%s (%s)"), Known.Label, Known.Folder);
        }
        return Kind;
    }

    ECheckBoxState SourceCatalogCheckState(bool bChecked) { return bChecked ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; }

    FText ChosenProfileText(const FString& Path)
    {
        const TSubclassOf<UFFXSkeletonProfile> Profile = FFXSourceCatalog::ChosenProfile(Path);
        return Profile ? FText::FromString(Profile.GetDefaultObject()->GetProfileName()) : FText();
    }

    TSharedRef<SWidget> ProfileMenuContent(const FString& Path)
    {
        FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection*/ true, nullptr);
        for (const TSubclassOf<UFFXSkeletonProfile>& Profile : FFXSourceCatalog::Profiles())
        {
            Menu.AddMenuEntry(
                FText::FromString(Profile.GetDefaultObject()->GetProfileName()),
                Profile->GetToolTipText(),
                FSlateIcon(),
                FUIAction(
                    FExecuteAction::CreateLambda([Path, Profile] { FFXSourceCatalog::SetProfile(Path, Profile); }),
                    FCanExecuteAction(),
                    FIsActionChecked::CreateLambda([Path, Profile] { return FFXSourceCatalog::ChosenProfile(Path) == Profile; })),
                NAME_None,
                EUserInterfaceActionType::RadioButton);
        }
        return Menu.MakeWidget();
    }

    class SCatalogRow : public SMultiColumnTableRow<SFFXSourceCatalog::FItemPtr>
    {
    public:
        SLATE_BEGIN_ARGS(SCatalogRow) {}
            SLATE_ARGUMENT(SFFXSourceCatalog::FItemPtr, Item)
            SLATE_ARGUMENT(TSharedPtr<FFFXCatalogReplacements>, Replacements)
        SLATE_END_ARGS()

        void Construct(const FArguments& InArgs, const TSharedRef<STableViewBase>& Owner)
        {
            Item = InArgs._Item;
            Replacements = InArgs._Replacements;
            FSuperRowType::Construct(FSuperRowType::FArguments(), Owner);
        }

        virtual TSharedRef<SWidget> GenerateWidgetForColumn(const FName& Column) override
        {
            if (!Item->Entry) return Column == ModelColumn ? GroupLabel() : SNullWidget::NullWidget;

            const FFFXCatalogEntry& Entry = *Item->Entry;
            if (Column == ModelColumn)
            {
                return SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth()[ SNew(SExpanderArrow, SharedThis(this)) ]
                    + SHorizontalBox::Slot().VAlign(VAlign_Center)[ SNew(STextBlock).Text(FText::FromString(Entry.Model.Path)) ];
            }
            if (Column == AnimationsColumn)
            {
                return SNew(STextBlock)
                    .Text(Entry.bDumped ? FText::AsNumber(Entry.Clips) : INVTEXT("not dumped"))
                    .ToolTipText(Entry.bDumped ? FText() : INVTEXT("Mounted, but not in the last dump. Run Dump FFX while the game is open."));
            }
            if (Column == MountedColumn) return MountToggle(Entry.Model.Path);
            if (Column == ReplacedColumn) return ReplaceToggle(Entry.Model.Path);
            return SNullWidget::NullWidget;
        }

    private:
        TSharedRef<SWidget> GroupLabel()
        {
            return SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth()[ SNew(SExpanderArrow, SharedThis(this)) ]
                + SHorizontalBox::Slot().VAlign(VAlign_Center)
                [
                    SNew(STextBlock)
                        .Font(FAppStyle::GetFontStyle("BoldFont"))
                        .Text(FText::FromString(FString::Printf(TEXT("%s \u00B7 %d"), *KindLabel(Item->Kind), Item->Children.Num())))
                ];
        }

        TSharedRef<SWidget> MountToggle(const FString& Path)
        {
            return SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SCheckBox)
                        .ToolTipText(INVTEXT("Mount this asset in the editor. These assets are never saved to the project and just serve as a reference."))
                        .IsChecked_Lambda([Path] { return SourceCatalogCheckState(FFXSourceCatalog::MountedProfile(Path) != nullptr); })
                        .OnCheckStateChanged_Lambda([Path](ECheckBoxState State) { FFXSourceCatalog::SetMounted(Path, State == ECheckBoxState::Checked); })
                ]
                + SHorizontalBox::Slot().FillWidth(1.0f).Padding(6.0f, 0.0f).VAlign(VAlign_Center)
                [
                    SNew(SComboButton)
                        .ToolTipText(INVTEXT("Pre-process the skeleton via selecting a common skeleton profile."))
                        .ButtonContent()[ SNew(STextBlock).Text_Lambda([Path] { return ChosenProfileText(Path); }) ]
                        .OnGetMenuContent_Lambda([Path] { return ProfileMenuContent(Path); })
                ];
        }

        TSharedRef<SWidget> ReplaceToggle(const FString& Path)
        {
            const TSharedPtr<FFFXCatalogReplacements> States = Replacements;

            return SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
                [
                    SNew(SCheckBox)
                        .ToolTipText(INVTEXT("Replace this actor in game with a UE5 asset."))
                        .IsChecked_Lambda([States, Path] { return SourceCatalogCheckState(States->IsEnabled(Path)); })
                        .OnCheckStateChanged_Lambda([States, Path](ECheckBoxState State) { States->SetEnabled(Path, State == ECheckBoxState::Checked); })
                ]
                + SHorizontalBox::Slot().FillWidth(1.0f).Padding(6.0f, 0.0f).VAlign(VAlign_Center)
                [
                    SNew(SComboButton)
                        .ToolTipText(INVTEXT("Select a blueprint that takes the place of the vanilla asset."))
                        .ButtonContent()
                        [
                            SNew(STextBlock)
                                .OverflowPolicy(ETextOverflowPolicy::Ellipsis)
                                .Text_Lambda([States, Path] { return FFXReplacedByMenu::Label(Path, *States); })
                        ]
                        .OnGetMenuContent_Lambda([States, Path] { return FFXReplacedByMenu::Make(Path, States.ToSharedRef()); })
                ];
        }

        SFFXSourceCatalog::FItemPtr Item;
        TSharedPtr<FFFXCatalogReplacements> Replacements;
    };
}

void SFFXSourceCatalog::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(4.0f)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1.0f)
            [
                SNew(SSearchBox)
                    .HintText(INVTEXT("Search models or Blueprints, e.g. m001"))
                    .OnTextChanged_Lambda([this](const FText& Text) { Filter = Text.ToString(); Rebuild(); })
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f).VAlign(VAlign_Center)
            [
                SNew(SCheckBox)
                    .IsChecked_Lambda([this] { return SourceCatalogCheckState(bMountedOnly); })
                    .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bMountedOnly = State == ECheckBoxState::Checked; Rebuild(); })
                    [ SNew(STextBlock).Text(INVTEXT("Mounted")) ]
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f).VAlign(VAlign_Center)
            [
                SNew(SCheckBox)
                    .IsChecked_Lambda([this] { return SourceCatalogCheckState(bReplacedOnly); })
                    .OnCheckStateChanged_Lambda([this](ECheckBoxState State) { bReplacedOnly = State == ECheckBoxState::Checked; Rebuild(); })
                    [ SNew(STextBlock).Text(INVTEXT("Replaced")) ]
            ]
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SButton)
                    .Text(INVTEXT("Refresh"))
                    .ToolTipText(INVTEXT("Reload the list from the last dump."))
                    .OnClicked_Lambda([this] { Refresh(); return FReply::Handled(); })
            ]
        ]
        + SVerticalBox::Slot().FillHeight(1.0f)
        [
            SAssignNew(Tree, STreeView<FItemPtr>)
                .TreeItemsSource(&Groups)
                .SelectionMode(ESelectionMode::Single)
                .OnGenerateRow(this, &SFFXSourceCatalog::MakeRow)
                .OnGetChildren_Lambda([](FItemPtr Item, TArray<FItemPtr>& Out) { Out = Item->Children; })
                .OnExpansionChanged_Lambda([this](FItemPtr Item, bool bExpanded)
                {
                    if (bExpanded) CollapsedKinds.Remove(Item->Kind);
                    else           CollapsedKinds.Add(Item->Kind);
                })
                .OnMouseButtonDoubleClick(this, &SFFXSourceCatalog::OnDoubleClick)
                .HeaderRow
                (
                    SNew(SHeaderRow)
                    + SHeaderRow::Column(ModelColumn).DefaultLabel(INVTEXT("Model")).FillWidth(0.3f)
                    + SHeaderRow::Column(AnimationsColumn).DefaultLabel(INVTEXT("Animations")).FillWidth(0.12f)
                    + SHeaderRow::Column(MountedColumn).DefaultLabel(INVTEXT("Mount")).FixedWidth(160.0f)
                    + SHeaderRow::Column(ReplacedColumn).DefaultLabel(INVTEXT("Replace")).FillWidth(0.45f)
                )
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(6.0f, 4.0f)
        [
            SNew(STextBlock)
                .Text_Lambda([this] { return Summary(); })
                .ToolTipText(INVTEXT("Double-click a mounted model to open its folder. Right-click its mesh there to create an IK Rig."))
        ]
    ];

    FFXSourceLibrary::OnRefreshed().AddSP(this, &SFFXSourceCatalog::Refresh);
    Replacements->Update();
    Refresh();
}

void SFFXSourceCatalog::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    Replacements->Update();
    const bool bFilterReadsReplacements = bReplacedOnly || !Filter.IsEmpty();
    if (bFilterReadsReplacements && Replacements->GetRevision() != FilteredReplacementRevision) Rebuild();
}

void SFFXSourceCatalog::Refresh()
{
    // Bot: A refresh after mounting leaves the entries alone, so the mounted filter rebuilds regardless.
    TArray<FFFXCatalogEntry> Scanned = FFXSourceCatalog::Scan();
    if (Scanned == Entries && !Groups.IsEmpty() && !bMountedOnly) return;

    Entries = MoveTemp(Scanned);
    Rebuild();
}

void SFFXSourceCatalog::Rebuild()
{
    FilteredReplacementRevision = Replacements->GetRevision();
    Groups.Reset();
    for (const FFFXCatalogEntry& Entry : Entries)
    {
        if (!Matches(Entry)) continue;

        if (Groups.IsEmpty() || Groups.Last()->Kind != Entry.Model.Kind)
        {
            Groups.Add(MakeShared<FItem>());
            Groups.Last()->Kind = Entry.Model.Kind;
        }

        FItemPtr Model = MakeShared<FItem>();
        Model->Entry = Entry;
        Groups.Last()->Children.Add(Model);
    }

    // Bot: Paths sort by kind folder; list kinds in FFX's own kind order instead.
    auto KindOrder = [](const FString& Kind)
    {
        return Algo::IndexOfByPredicate(FFXModelPath::Kinds, [&Kind](const FFXModelPath::FKind& Known) { return Kind == Known.Folder; });
    };
    Groups.StableSort([&KindOrder](const FItemPtr& A, const FItemPtr& B) { return KindOrder(A->Kind) < KindOrder(B->Kind); });

    for (const FItemPtr& Group : Groups) Tree->SetItemExpansion(Group, !CollapsedKinds.Contains(Group->Kind));
    Tree->RequestTreeRefresh();
}

bool SFFXSourceCatalog::Matches(const FFFXCatalogEntry& Entry) const
{
    if (bMountedOnly && !FFXSourceCatalog::MountedProfile(Entry.Model.Path)) return false;
    if (bReplacedOnly && !Replacements->IsEnabled(Entry.Model.Path)) return false;
    return Filter.IsEmpty() || Entry.Model.Path.Contains(Filter) || Replacements->IsReplacedByMatching(Entry.Model.Path, Filter);
}

TSharedRef<ITableRow> SFFXSourceCatalog::MakeRow(FItemPtr Item, const TSharedRef<STableViewBase>& Owner)
{
    return SNew(SCatalogRow, Owner).Item(Item).Replacements(Replacements);
}

void SFFXSourceCatalog::OnDoubleClick(FItemPtr Item)
{
    if (!Item->Entry)
    {
        Tree->SetItemExpansion(Item, !Tree->IsItemExpanded(Item));
        return;
    }
    if (!FFXSourceCatalog::MountedProfile(Item->Entry->Model.Path) || !Item->Entry->bDumped) return;

    FContentBrowserModule& ContentBrowser = FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser"));
    ContentBrowser.Get().SyncBrowserToFolders({ Item->Entry->Model.Folder });
}

FText SFFXSourceCatalog::Summary() const
{
    const int32 DumpedCount = Algo::CountIf(Entries, [](const FFFXCatalogEntry& Entry) { return Entry.bDumped; });
    return FText::FromString(FString::Printf(TEXT("%d dumped \u00B7 %d mounted \u00B7 %d replaced"),
                                             DumpedCount, FFXSourceCatalog::MountedCount(), Replacements->NumEnabled()));
}

#endif
