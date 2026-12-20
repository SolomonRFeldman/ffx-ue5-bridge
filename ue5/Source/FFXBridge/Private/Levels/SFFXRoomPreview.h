#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Widgets/SCompoundWidget.h"

class SVerticalBox;

// Bot: The FFX Rooms tab: around the open room level, the base and the room's other levels in load order, each previewed
// with a tick box, with the order editable.
class SFFXRoomPreview : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXRoomPreview) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual ~SFFXRoomPreview() override;

private:
    TSharedPtr<SVerticalBox> LevelRows;

    FText Status() const;
    void Refill();
};

#endif
