#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/SListView.h"

class SSearchBox;
class SWindow;

// Bot: The New FFX Room Level window: every FFX room, searchable, each with the mods that already have a level for it,
// and the mod to make the new level in.
class SFFXNewRoomLevel : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXNewRoomLevel) {}
        SLATE_ARGUMENT(TArray<FString>, Rooms)
        SLATE_ARGUMENT(TWeakPtr<SWindow>, Window)
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);

    // Bot: FFX's name for the room picked, unset when the window closed without one.
    const TOptional<FString>& GetPicked() const { return Picked; }
    TSharedPtr<SWidget> GetSearchBox() const;

private:
    struct FRoom
    {
        FString LevelName;
        FString Label;
        FString ExistingLevels;
    };
    using FRoomPtr = TSharedPtr<FRoom>;

    TArray<FRoomPtr> AllRooms;
    TArray<FRoomPtr> ShownRooms;
    TSharedPtr<SListView<FRoomPtr>> List;
    TSharedPtr<SSearchBox> Search;
    TWeakPtr<SWindow> Window;
    TOptional<FString> Picked;

    void Filter(const FText& Text);
    TSharedRef<ITableRow> MakeRow(FRoomPtr Room, const TSharedRef<STableViewBase>& Owner) const;
    FRoomPtr Selected() const;
    bool CanCreate() const;
    FText CreateLabel() const;
    void Create();
};

#endif
