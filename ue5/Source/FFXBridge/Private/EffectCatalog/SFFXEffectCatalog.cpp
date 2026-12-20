#include "EffectCatalog/SFFXEffectCatalog.h"

#if WITH_EDITOR

#include "EffectCatalog/FFXBattleEffectSection.h"
#include "EffectCatalog/FFXFieldEffectSection.h"
#include "EffectCatalog/FFXSpellSection.h"
#include "EffectCatalog/SFFXEffectTree.h"
#include "Editor.h"
#include "GameFramework/Actor.h"
#include "Selection.h"
#include "Widgets/Input/SSegmentedControl.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"

void SFFXEffectCatalog::Construct(const FArguments& InArgs)
{
    const TPair<FText, TSharedRef<IFFXEffectSection>> Families[] = {
        { INVTEXT("Battle effects"), MakeShared<FFFXBattleEffectSection>() },
        { INVTEXT("Spells"),         MakeShared<FFFXSpellSection>() },
        { INVTEXT("Field effects"),  MakeShared<FFFXFieldEffectSection>() },
    };

    TSharedRef<SSegmentedControl<int32>> Picker = SNew(SSegmentedControl<int32>)
        .Value_Lambda([this] { return Shown; })
        .OnValueChanged_Lambda([this](int32 Index) { Shown = Index; Switcher->SetActiveWidgetIndex(Index); });
    SAssignNew(Switcher, SWidgetSwitcher);

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Families); ++Index)
    {
        Picker->AddSlot(Index).Text(Families[Index].Key);
        const TSharedRef<SFFXEffectTree> Section = SNew(SFFXEffectTree).Section(Families[Index].Value);
        Sections.Add(Section);
        Switcher->AddSlot()[ Section ];
    }

    ChildSlot
    [
        SNew(SVerticalBox)
        + SVerticalBox::Slot().AutoHeight().Padding(4.0f).HAlign(HAlign_Left)[ Picker ]
        + SVerticalBox::Slot().FillHeight(1.0f)[ Switcher.ToSharedRef() ]
    ];

    USelection::SelectionChangedEvent.AddSP(this, &SFFXEffectCatalog::OnEditorSelectionChanged);
}

void SFFXEffectCatalog::OnEditorSelectionChanged(UObject* Selection)
{
    if (!GEditor || Selection != GEditor->GetSelectedActors()) return;

    // Bot: The actor selected last, as the details panel shows it.
    const AActor* Actor = GEditor->GetSelectedActors()->GetBottom<AActor>();
    if (Actor == nullptr) return;

    for (int32 Index = 0; Index < Sections.Num(); ++Index)
    {
        if (!Sections[Index]->RevealRowOf(*Actor)) continue;
        Shown = Index;
        Switcher->SetActiveWidgetIndex(Index);
        return;
    }
}

void SFFXEffectCatalog::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
    SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
    for (const TSharedRef<SFFXEffectTree>& Section : Sections) Section->Update();
}

#endif
