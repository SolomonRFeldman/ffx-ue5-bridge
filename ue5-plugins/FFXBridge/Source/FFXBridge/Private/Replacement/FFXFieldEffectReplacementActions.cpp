#include "Replacement/FFXFieldEffectReplacementActions.h"

#if WITH_EDITOR

#include "FFXEditorNotify.h"
#include "LevelExtract/FFXFieldEffectProxyTags.h"
#include "Replacement/FFXReplacementSubsystem.h"

#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/Selection.h"
#include "GameFramework/Actor.h"
#include "ToolMenus.h"

namespace
{
    const FName OwnerName(TEXT("FFXFieldEffectReplacement"));

    FDelegateHandle StartupHandle;

    // Bot: Each selected field effect proxy's definition, named "<kind> (<level>)" after the first
    // proxy selected with it.
    TMap<FString, FString> SelectedDefinitionNames()
    {
        TMap<FString, FString> NamesByDefinition;
        if (!GEditor) return NamesByDefinition;

        for (FSelectionIterator It(GEditor->GetSelectedActorIterator()); It; ++It)
        {
            const AActor* Actor = Cast<AActor>(*It);
            FFXFieldEffectProxyTags::FIdentity Identity;
            if (!Actor || !FFXFieldEffectProxyTags::TryRead(*Actor, Identity)) continue;

            NamesByDefinition.FindOrAdd(Identity.Definition,
                FString::Printf(TEXT("%s (%s)"), *Identity.Kind, *Identity.LevelName));
        }

        return NamesByDefinition;
    }

    void OnReplaceEverywhere()
    {
        const TMap<FString, FString> NamesByDefinition = SelectedDefinitionNames();
        if (NamesByDefinition.IsEmpty()) return;

        GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->AddFieldEffectReplacements(NamesByDefinition);

        FFXEditorNotify::Show(FString::Printf(TEXT("Replaced %d field effect(s) in every room they appear in"),
                                              NamesByDefinition.Num()), true);
    }

    void OnRestore()
    {
        TArray<FString> Definitions;
        SelectedDefinitionNames().GetKeys(Definitions);
        if (Definitions.IsEmpty()) return;

        GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>()->RemoveFieldEffectReplacements(Definitions);

        FFXEditorNotify::Show(FString::Printf(TEXT("Restored %d field effect(s) everywhere"), Definitions.Num()), true);
    }

    void RegisterMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(OwnerName);

        UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.ActorContextMenu");

        Menu->AddDynamicSection("FFXFieldEffectReplacement", FNewToolMenuDelegate::CreateLambda([](UToolMenu* InMenu)
        {
            if (SelectedDefinitionNames().IsEmpty()) return;

            FToolMenuSection& Section = InMenu->AddSection("FFXFieldEffectReplacement", INVTEXT("FFX Field Effect"));

            Section.AddMenuEntry(
                "FFXReplaceFieldEffect",
                INVTEXT("Replace Effect Everywhere"),
                INVTEXT("Stop mirroring the selected proxies' effects in every room they appear in; place stand-in art in each room's level."),
                FSlateIcon(),
                FUIAction(FExecuteAction::CreateStatic(&OnReplaceEverywhere)));

            Section.AddMenuEntry(
                "FFXRestoreFieldEffect",
                INVTEXT("Restore Effect"),
                INVTEXT("Remove the selected proxies' effects from the ReplacementMap; FFX's effect is mirrored again everywhere."),
                FSlateIcon(),
                FUIAction(FExecuteAction::CreateStatic(&OnRestore)));
        }));
    }
}

void FFXFieldEffectReplacementActions::Register()
{
    StartupHandle = UToolMenus::RegisterStartupCallback(
        FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterMenus));
}

void FFXFieldEffectReplacementActions::Unregister()
{
    UToolMenus::UnRegisterStartupCallback(StartupHandle);

    if (UToolMenus* Menus = UToolMenus::TryGet())
    {
        Menus->UnregisterOwner(OwnerName);
    }
}

#endif
