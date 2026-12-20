#include "Mods/SFFXAuthoringRootPicker.h"

#if WITH_EDITOR

#include "Framework/MultiBox/MultiBoxBuilder.h"
#include "Mods/FFXModLoadOrder.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Widgets/Input/SComboButton.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    TSharedRef<SWidget> AuthoringRootMenu()
    {
        FMenuBuilder Menu(/*bInShouldCloseWindowAfterMenuSelection*/ true, nullptr);
        for (const FString& Root : FFXModLoadOrder::Read().Roots())
        {
            Menu.AddMenuEntry(FText::FromString(FFXModLoadOrder::LabelOf(Root)), FText::FromString(TEXT("/") + Root), FSlateIcon(),
                              FUIAction(FExecuteAction::CreateLambda([Root] { UFFXReplacementSubsystem::Get().SetAuthoringRoot(Root); }), FCanExecuteAction(),
                                        FIsActionChecked::CreateLambda([Root] { return UFFXReplacementSubsystem::Get().GetAuthoringRoot().Equals(Root, ESearchCase::IgnoreCase); })),
                              NAME_None, EUserInterfaceActionType::RadioButton);
        }
        return Menu.MakeWidget();
    }
}

void SFFXAuthoringRootPicker::Construct(const FArguments& InArgs)
{
    ChildSlot
    [
        SNew(SComboButton)
            .ToolTipText(INVTEXT("Whose stand-ins the FFX Actors and FFX Effects tabs show and edit, and the mod New FFX Room Level makes room levels in: "
                                 "the project's or a mod's from Mods/loadorder. Edits save to its Blueprints; another mod's that plays instead shows as \"in game\"."))
            .ButtonContent()
            [
                SNew(STextBlock).Text_Lambda([] { return FText::FromString(TEXT("Editing: ") + FFXModLoadOrder::LabelOf(UFFXReplacementSubsystem::Get().GetAuthoringRoot())); })
            ]
            .OnGetMenuContent_Static(&AuthoringRootMenu)
    ];
}

#endif
