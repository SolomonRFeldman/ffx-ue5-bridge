#include "Replacement/FFXReplacementActions.h"

#if WITH_EDITOR

#include "FFXEditorNotify.h"
#include "LevelExtract/FFXFieldEffectProxyTags.h"
#include "LevelExtract/FFXLevelProxyTags.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/Selection.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Actor.h"
#include "ToolMenus.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FName ReplacementActionsOwnerName(TEXT("FFXReplacement"));

    FDelegateHandle ReplacementActionsStartupHandle;

    // Bot: The selection splits by the proxy tag: proxies name the FFX shapes being replaced
    // (tags are FFXProxy, level name, shape name); every other selected actor except a field effect
    // proxy is replacement art.
    // A replacement pertains to one room, so proxies from two rooms make the selection invalid.
    struct FSelectionSplit
    {
        FString LevelName;
        TArray<FString> ShapeNames;
        TArray<FSoftObjectPath> ReplacedBy;
        bool bMixedRooms = false;
    };

    FSelectionSplit SplitSelection()
    {
        FSelectionSplit Split;
        if (!GEditor) return Split;

        for (FSelectionIterator It(GEditor->GetSelectedActorIterator()); It; ++It)
        {
            AActor* Actor = Cast<AActor>(*It);
            if (!Actor || Actor->ActorHasTag(FFXFieldEffectProxyTags::Marker)) continue;

            if (Actor->ActorHasTag(FFXLevelProxyTags::Marker))
            {
                if (Actor->Tags.Num() < 3) continue;

                const FString Level = Actor->Tags[1].ToString();
                if (Split.LevelName.IsEmpty()) Split.LevelName = Level;
                else if (Split.LevelName != Level) Split.bMixedRooms = true;

                Split.ShapeNames.Add(Actor->Tags[2].ToString());
            }
            else
            {
                Split.ReplacedBy.Emplace(FSoftObjectPath(Actor));
            }
        }

        return Split;
    }

    bool PromptForName(FString& OutName)
    {
        // Bot: The modal runs synchronously inside this scope, so reference captures stay valid.
        bool bConfirmed = false;
        TSharedPtr<SWindow> WindowPtr;

        auto Confirm = [&bConfirmed, &WindowPtr]()
        {
            bConfirmed = true;
            if (WindowPtr.IsValid()) WindowPtr->RequestDestroyWindow();
        };

        TSharedRef<SEditableTextBox> TextBox = SNew(SEditableTextBox)
            .MinDesiredWidth(260.0f)
            .OnTextCommitted_Lambda([&Confirm](const FText&, ETextCommit::Type CommitType)
            {
                if (CommitType == ETextCommit::OnEnter) Confirm();
            });

        TSharedRef<SWindow> Window = SNew(SWindow)
            .Title(INVTEXT("New FFX Replacement"))
            .SizingRule(ESizingRule::Autosized)
            .SupportsMaximize(false)
            .SupportsMinimize(false);
        WindowPtr = Window;

        Window->SetContent(
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().Padding(12.0f, 12.0f, 12.0f, 4.0f)
            [
                SNew(STextBlock).Text(INVTEXT("Replacement name (e.g. Skybox):"))
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(12.0f, 0.0f, 12.0f, 8.0f)
            [
                TextBox
            ]
            + SVerticalBox::Slot().AutoHeight().Padding(12.0f, 0.0f, 12.0f, 12.0f).HAlign(HAlign_Right)
            [
                SNew(SHorizontalBox)
                + SHorizontalBox::Slot().AutoWidth().Padding(0.0f, 0.0f, 8.0f, 0.0f)
                [
                    SNew(SButton).Text(INVTEXT("Create"))
                        .OnClicked_Lambda([&Confirm]() { Confirm(); return FReply::Handled(); })
                ]
                + SHorizontalBox::Slot().AutoWidth()
                [
                    SNew(SButton).Text(INVTEXT("Cancel"))
                        .OnClicked_Lambda([&WindowPtr]()
                        {
                            if (WindowPtr.IsValid()) WindowPtr->RequestDestroyWindow();
                            return FReply::Handled();
                        })
                ]
            ]);

        Window->SetWidgetToFocusOnActivate(TextBox);
        FSlateApplication::Get().AddModalWindow(Window, nullptr);

        OutName = TextBox->GetText().ToString().TrimStartAndEnd();
        return bConfirmed && !OutName.IsEmpty();
    }

    bool RejectMixed(const FSelectionSplit& Split)
    {
        if (!Split.bMixedRooms) return false;

        FFXEditorNotify::Show(TEXT("The selected proxies span two rooms; a replacement pertains to one."), false);
        return true;
    }

    void OnCreate()
    {
        const FSelectionSplit Split = SplitSelection();
        if (Split.ShapeNames.IsEmpty() || RejectMixed(Split)) return;

        FString Name;
        if (!PromptForName(Name)) return;

        // Bot: Cannot fail: the proxies fix the level, and (level, name) either exists or is created.
        GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()
            ->AddToReplacement(Name, Split.LevelName, Split.ShapeNames, Split.ReplacedBy);

        FFXEditorNotify::Show(FString::Printf(TEXT("'%s': %d shape(s), %d placed actor(s)"),
                               *Name, Split.ShapeNames.Num(), Split.ReplacedBy.Num()), true);
    }

    void OnAddTo(FString Name)
    {
        const FSelectionSplit Split = SplitSelection();
        if ((Split.ShapeNames.IsEmpty() && Split.ReplacedBy.IsEmpty()) || RejectMixed(Split)) return;

        const bool bAdded = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()
            ->AddToReplacement(Name, Split.LevelName, Split.ShapeNames, Split.ReplacedBy);

        FFXEditorNotify::Show(bAdded
                   ? FString::Printf(TEXT("'%s': added %d shape(s), %d placed actor(s)"),
                                     *Name, Split.ShapeNames.Num(), Split.ReplacedBy.Num())
                   : FString::Printf(TEXT("'%s' is ambiguous - select a proxy to say which room"), *Name),
               bAdded);
    }

    void OnRemove()
    {
        const FSelectionSplit Split = SplitSelection();
        if (Split.ShapeNames.IsEmpty() || RejectMixed(Split)) return;

        GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->RemoveShapes(Split.LevelName, Split.ShapeNames);
        FFXEditorNotify::Show(FString::Printf(TEXT("Removed %d shape(s) from the ReplacementMap"), Split.ShapeNames.Num()), true);
    }

    void RegisterReplacementActionsMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(ReplacementActionsOwnerName);

        UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.ActorContextMenu");

        Menu->AddDynamicSection("FFXReplacement", FNewToolMenuDelegate::CreateLambda([](UToolMenu* InMenu)
        {
            const FSelectionSplit Split = SplitSelection();

            const TArray<FString> Names = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()
                ->ReplacementNames(Split.LevelName);

            const bool bCanCreate = Split.ShapeNames.Num() > 0;
            const bool bCanAddTo  = Names.Num() > 0 && (Split.ShapeNames.Num() > 0 || Split.ReplacedBy.Num() > 0);
            if (!bCanCreate && !bCanAddTo) return;

            FToolMenuSection& Section = InMenu->AddSection("FFXReplacement", INVTEXT("FFX Replacement"));

            if (bCanCreate)
            {
                Section.AddMenuEntry(
                    "FFXCreateReplacement",
                    INVTEXT("Create FFX Replacement..."),
                    INVTEXT("Name a replacement from the selection: proxies become the replaced FFX shapes, every other selected actor becomes its placed art."),
                    FSlateIcon(),
                    FUIAction(FExecuteAction::CreateStatic(&OnCreate)));
            }

            if (bCanAddTo)
            {
                Section.AddSubMenu(
                    "FFXAddToReplacement",
                    INVTEXT("Add Selection to Replacement"),
                    INVTEXT("Add the selected proxies and placed actors to an existing replacement."),
                    FNewToolMenuDelegate::CreateLambda([Names](UToolMenu* SubMenu)
                    {
                        FToolMenuSection& SubSection = SubMenu->AddSection("FFXReplacementNames");
                        for (const FString& Name : Names)
                        {
                            SubSection.AddMenuEntry(
                                FName(*Name),
                                FText::FromString(Name),
                                FText(),
                                FSlateIcon(),
                                FUIAction(FExecuteAction::CreateStatic(&OnAddTo, Name)));
                        }
                    }));
            }

            if (bCanCreate)
            {
                Section.AddMenuEntry(
                    "FFXRemoveShapes",
                    INVTEXT("Remove from ReplacementMap"),
                    INVTEXT("Pull the selected proxies' shapes out of every replacement; their FFX capture resumes."),
                    FSlateIcon(),
                    FUIAction(FExecuteAction::CreateStatic(&OnRemove)));
            }
        }));
    }
}

void FFXReplacementActions::Register()
{
    ReplacementActionsStartupHandle = UToolMenus::RegisterStartupCallback(
        FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterReplacementActionsMenus));
}

void FFXReplacementActions::Unregister()
{
    UToolMenus::UnRegisterStartupCallback(ReplacementActionsStartupHandle);

    if (UToolMenus* Menus = UToolMenus::TryGet())
    {
        Menus->UnregisterOwner(ReplacementActionsOwnerName);
    }
}

#endif
