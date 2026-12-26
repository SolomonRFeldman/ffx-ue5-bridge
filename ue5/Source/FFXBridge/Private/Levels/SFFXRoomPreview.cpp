#include "Levels/SFFXRoomPreview.h"

#if WITH_EDITOR

#include "Levels/FFXRoomPreview.h"
#include "Misc/PackageName.h"
#include "Mods/FFXModLoadOrder.h"
#include "Styling/AppStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    TSharedRef<SWidget> Heading(const FText& Text)
    {
        return SNew(STextBlock).Text(Text).Font(FAppStyle::GetFontStyle("BoldFont"));
    }

    TSharedRef<SWidget> MoveButton(const FString& Root, int32 Direction, bool bEnabled)
    {
        return SNew(SButton)
            .IsEnabled(bEnabled)
            .ToolTipText(Direction < 0 ? INVTEXT("Earlier in Mods/loadorder: loses to the mods below it") : INVTEXT("Later in Mods/loadorder: wins over the mods above it"))
            .OnClicked_Lambda([Root, Direction] { FFXRoomPreview::Get().MoveMod(Root, Direction); return FReply::Handled(); })
            [
                SNew(STextBlock).Text(Direction < 0 ? INVTEXT("▲") : INVTEXT("▼"))
            ];
    }
}

void SFFXRoomPreview::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SNew(SScrollBox)
        + SScrollBox::Slot().Padding(8)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
            [
                SNew(STextBlock).Text(this, &SFFXRoomPreview::Status).AutoWrapText(true)
            ]
            + SVerticalBox::Slot().AutoHeight()
            [
                SAssignNew(LevelRows, SVerticalBox)
            ]
        ]
    ];

    FFXRoomPreview::Get().OnChanged.AddSP(this, &SFFXRoomPreview::Refill);
    Refill();
}

SFFXRoomPreview::~SFFXRoomPreview()
{
    FFXRoomPreview::Get().OnChanged.RemoveAll(this);
}

FText SFFXRoomPreview::Status() const
{
    const FFXRoomPreview& Preview = FFXRoomPreview::Get();
    if (Preview.GetRoom().IsEmpty())
        return INVTEXT("Open a room level (/<Mod>/FFX/Levels/..._<room>) to preview the levels around it, or make one with New FFX Room Level.");
    if (!Preview.IsEditedListed())
        return FText::FromString(FString::Printf(TEXT("%s's mod isn't in Mods/loadorder, so the editor never streams it; add it to see where it ranks."), *Preview.GetEditedPackage()));
    return FText::FromString(FString::Printf(TEXT("Editing %s, a level of %s. Levels below are in Mods/loadorder's order: later lines win."),
                                             *FPackageName::GetShortName(Preview.GetEditedPackage()), *Preview.GetRoom()));
}

void SFFXRoomPreview::Refill()
{
    const FFXRoomPreview& Preview = FFXRoomPreview::Get();
    LevelRows->ClearChildren();
    if (Preview.GetRoom().IsEmpty()) return;

    const TArray<FString> Mods = Preview.GetMovableMods();

    FString Group;
    for (const FFXRoomPreview::FLevel& Level : Preview.GetLevels())
    {
        const FString Root = FFXModLoadOrder::MountRootOf(Level.Asset.PackageName);
        const FString ThisGroup = Level.bBase ? TEXT("Base level") : FFXModLoadOrder::LabelOf(Root);
        if (ThisGroup != Group)
        {
            Group = ThisGroup;
            const int32 Index = Mods.IndexOfByKey(Root);
            TSharedRef<SHorizontalBox> Header = SNew(SHorizontalBox)
                + SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[ Heading(FText::FromString(Group)) ];
            if (Index != INDEX_NONE)
            {
                Header->AddSlot().AutoWidth()[ MoveButton(Root, -1, Index > 0) ];
                Header->AddSlot().AutoWidth()[ MoveButton(Root, 1, Index < Mods.Num() - 1) ];
            }
            LevelRows->AddSlot().AutoHeight().Padding(0, 8, 0, 2)[ Header ];
        }

        const FString PackageName = Level.Asset.PackageName;
        const FText Name = FText::FromString(FPackageName::GetShortName(PackageName));
        TSharedRef<SWidget> Row = Level.bEdited
            ? StaticCastSharedRef<SWidget>(SNew(STextBlock).Text(FText::Format(INVTEXT("{0} (editing)"), Name)))
            : StaticCastSharedRef<SWidget>(SNew(SCheckBox)
                .IsChecked(Level.bShown ? ECheckBoxState::Checked : ECheckBoxState::Unchecked)
                .ToolTipText(FText::FromString(PackageName))
                .OnCheckStateChanged_Lambda([PackageName](ECheckBoxState State) { FFXRoomPreview::Get().SetShown(PackageName, State == ECheckBoxState::Checked); })
                [
                    SNew(STextBlock).Text(Name)
                ]);
        LevelRows->AddSlot().AutoHeight().Padding(12, 1, 0, 1)[ Row ];
    }
}

#endif
