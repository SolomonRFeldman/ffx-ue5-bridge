#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "Widgets/SCompoundWidget.h"

class SFFXEffectTree;
class SWidgetSwitcher;

// Bot: The FFX Effects tab: battle effects, spells and field effects, one section shown at a time. Each row picks
// what UE5 shows in place of FFX's effect, written onto a stand-in Blueprint.
class SFFXEffectCatalog : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SFFXEffectCatalog) {}
    SLATE_END_ARGS()

    void Construct(const FArguments& InArgs);
    virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
    // Bot: Selecting an FFX Proxies marker in the level shows its row.
    void OnEditorSelectionChanged(UObject* Selection);

    TArray<TSharedRef<SFFXEffectTree>> Sections;
    TSharedPtr<SWidgetSwitcher> Switcher;
    int32 Shown = 0;
};

#endif
