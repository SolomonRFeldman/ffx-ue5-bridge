#include "Levels/SFFXNewRoomLevel.h"

#if WITH_EDITOR

#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXRoomLevelNaming.h"
#include "Levels/FFXSceneIdentity.h"
#include "Misc/PackageName.h"
#include "Mods/FFXModLoadOrder.h"
#include "Mods/SFFXAuthoringRootPicker.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    FString RoomLabel(const FString& LevelName)
    {
        FString AreaCode, Folder;
        FFXSceneIdentityReader::ParseAreaAndFolder(LevelName, AreaCode, Folder);
        const FString Area = FFXRoomLevelNaming::AreaName(AreaCode);
        const FString Label = Area == AreaCode ? Folder : FString::Printf(TEXT("%s  %s"), *Area, *Folder);
        return LevelName.StartsWith(TEXT("btlmap/")) ? Label + TEXT("  (battle)") : Label;
    }

    bool IsProjectRoot(const FString& Root)
    {
        return Root.Equals(FFXModLoadOrder::ProjectRoot, ESearchCase::IgnoreCase);
    }
}

void SFFXNewRoomLevel::Construct(const FArguments& InArgs)
{
    Window = InArgs._Window;

    const TArray<FFXRoomLevelAsset> Existing = FFXRoomLevelDiscovery::FindAll();
    for (const FString& LevelName : InArgs._Rooms)
    {
        TArray<FString> Mods;
        for (const FFXRoomLevelAsset& Level : Existing)
        {
            if (FFXRoomLevelDiscovery::IsLevelOfRoom(Level.PackageName, LevelName))
                Mods.AddUnique(FFXModLoadOrder::LabelOf(FFXModLoadOrder::MountRootOf(Level.PackageName)));
        }
        AllRooms.Add(MakeShared<FRoom>(FRoom{ LevelName, RoomLabel(LevelName), FString::Join(Mods, TEXT(", ")) }));
    }
    ShownRooms = AllRooms;

    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(8, 8, 8, 4)
        [
            SAssignNew(Search, SSearchBox)
                .HintText(INVTEXT("Search rooms: area or folder, e.g. Besaid or bsil05. Enter makes the first match."))
                .OnTextChanged(this, &SFFXNewRoomLevel::Filter)
                .OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type Commit) { if (Commit == ETextCommit::OnEnter && CanCreate()) Create(); })
        ]
        + SVerticalBox::Slot().FillHeight(1).Padding(8, 0)
        [
            SAssignNew(List, SListView<FRoomPtr>)
                .ListItemsSource(&ShownRooms)
                .SelectionMode(ESelectionMode::Single)
                .OnGenerateRow(this, &SFFXNewRoomLevel::MakeRow)
                .OnMouseButtonDoubleClick_Lambda([this](FRoomPtr) { if (CanCreate()) Create(); })
        ]
        + SVerticalBox::Slot().AutoHeight().Padding(8)
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 8, 0)
            [
                SNew(SFFXAuthoringRootPicker)
            ]
            + SHorizontalBox::Slot().FillWidth(1)
            + SHorizontalBox::Slot().AutoWidth()
            [
                SNew(SButton)
                    .IsEnabled(this, &SFFXNewRoomLevel::CanCreate)
                    .OnClicked_Lambda([this] { Create(); return FReply::Handled(); })
                    [
                        SNew(STextBlock).Text(this, &SFFXNewRoomLevel::CreateLabel)
                    ]
            ]
        ]
    ];
}

TSharedPtr<SWidget> SFFXNewRoomLevel::GetSearchBox() const
{
    return Search;
}

void SFFXNewRoomLevel::Filter(const FText& Text)
{
    const FString Needle = Text.ToString().TrimStartAndEnd();
    ShownRooms = AllRooms.FilterByPredicate([&Needle](const FRoomPtr& Room)
    {
        return Needle.IsEmpty() || Room->Label.Contains(Needle) || Room->LevelName.Contains(Needle);
    });
    List->RequestListRefresh();
    if (ShownRooms.Contains(Selected())) return;
    if (ShownRooms.IsEmpty() || Needle.IsEmpty()) List->ClearSelection();
    else List->SetSelection(ShownRooms[0]);
}

TSharedRef<ITableRow> SFFXNewRoomLevel::MakeRow(FRoomPtr Room, const TSharedRef<STableViewBase>& Owner) const
{
    return SNew(STableRow<FRoomPtr>, Owner)
        .ToolTipText(FText::FromString(Room->LevelName))
        [
            SNew(SHorizontalBox)
            + SHorizontalBox::Slot().FillWidth(1).Padding(4, 2)
            [
                SNew(STextBlock).Text(FText::FromString(Room->Label))
            ]
            + SHorizontalBox::Slot().AutoWidth().Padding(4, 2)
            [
                SNew(STextBlock)
                    .Text(FText::FromString(Room->ExistingLevels))
                    .ColorAndOpacity(FSlateColor::UseSubduedForeground())
            ]
        ];
}

SFFXNewRoomLevel::FRoomPtr SFFXNewRoomLevel::Selected() const
{
    const TArray<FRoomPtr> Selection = List->GetSelectedItems();
    return Selection.IsEmpty() ? nullptr : Selection[0];
}

bool SFFXNewRoomLevel::CanCreate() const
{
    return Selected().IsValid() && !IsProjectRoot(UFFXReplacementSubsystem::Get().GetAuthoringRoot());
}

FText SFFXNewRoomLevel::CreateLabel() const
{
    const FString& Root = UFFXReplacementSubsystem::Get().GetAuthoringRoot();
    if (IsProjectRoot(Root)) return INVTEXT("Pick a mod: room levels live in mods");

    const FRoomPtr Room = Selected();
    if (!Room) return INVTEXT("Pick a room");

    const FString PackageName = FFXRoomLevelNaming::PackageName(Root, Room->LevelName);
    const TCHAR* Verb = FPackageName::DoesPackageExist(PackageName) ? TEXT("Open") : TEXT("Create");
    return FText::FromString(FString::Printf(TEXT("%s %s in %s"), Verb, *FPackageName::GetShortName(PackageName), *FFXModLoadOrder::LabelOf(Root)));
}

void SFFXNewRoomLevel::Create()
{
    Picked = Selected()->LevelName;
    if (const TSharedPtr<SWindow> Pinned = Window.Pin()) Pinned->RequestDestroyWindow();
}

#endif
