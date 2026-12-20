#include "Levels/FFXRoomReplacementActions.h"

#if WITH_EDITOR

#include "FFXEditorNotify.h"
#include "LevelExtract/FFXFieldEffectProxyTags.h"
#include "LevelExtract/FFXLevelProxyTags.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXRoomReplacementComponent.h"

#include "Editor.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/Selection.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "ScopedTransaction.h"
#include "ToolMenus.h"

namespace
{
    const FName ReplacementActionsOwnerName(TEXT("FFXReplacement"));
    const FName HostsFolder(TEXT("Replacements"));
    const TCHAR* HostLabel = TEXT("Hidden FFX Shapes");

    FDelegateHandle ReplacementActionsStartupHandle;

    // Bot: The selection splits by the proxy tag: proxies name the FFX shapes being replaced
    // (tags are FFXProxy, level name, shape name); every other selected actor except a field effect
    // proxy is art standing in for them. Proxies from two rooms make the selection invalid.
    struct FSelectionSplit
    {
        FString LevelName;
        TArray<FString> ShapeNames;
        TArray<AActor*> Art;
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
                Split.Art.Add(Actor);
            }
        }

        return Split;
    }

    // Bot: The room level the claims go in: the selected art's, or the one being edited when only proxies are selected.
    // Null, with the reason shown, when that isn't one level of the proxies' room.
    ULevel* TargetLevel(const FSelectionSplit& Split)
    {
        UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
        ULevel* Level = Split.Art.IsEmpty() ? (World ? World->GetCurrentLevel() : nullptr) : Split.Art[0]->GetLevel();
        if (!Level) return nullptr;

        for (const AActor* Actor : Split.Art)
        {
            if (Actor->GetLevel() == Level) continue;
            FFXEditorNotify::Show(TEXT("The selected actors span two levels; claim each level's shapes on its own."), false);
            return nullptr;
        }

        const FString PackageName = Level->GetOutermost()->GetName();
        if (!FFXRoomLevelDiscovery::IsRoomLevel(PackageName))
        {
            FFXEditorNotify::Show(FString::Printf(TEXT("%s isn't a room level (/<Mod>/FFX/Levels/...)."), *PackageName), false);
            return nullptr;
        }
        if (!FFXRoomLevelDiscovery::IsLevelOfRoom(PackageName, Split.LevelName))
        {
            FFXEditorNotify::Show(FString::Printf(TEXT("%s isn't a level of %s, the room the selected proxies are from."), *PackageName, *Split.LevelName), false);
            return nullptr;
        }
        return Level;
    }

    TArray<UFFXRoomReplacementComponent*> ComponentsIn(const ULevel& Level)
    {
        TArray<UFFXRoomReplacementComponent*> Components;
        for (const AActor* Actor : Level.Actors)
        {
            if (IsValid(Actor)) Components.Append(UFFXRoomReplacementComponent::On(*Actor));
        }
        return Components;
    }

    UFFXRoomReplacementComponent* ComponentOn(AActor& Actor)
    {
        const TArray<UFFXRoomReplacementComponent*> Existing = UFFXRoomReplacementComponent::On(Actor);
        if (!Existing.IsEmpty()) return Existing[0];

        Actor.Modify();
        UFFXRoomReplacementComponent* Component = NewObject<UFFXRoomReplacementComponent>(
            &Actor, MakeUniqueObjectName(&Actor, UFFXRoomReplacementComponent::StaticClass(), TEXT("FFXReplacement")), RF_Transactional);
        Actor.AddInstanceComponent(Component);
        Component->RegisterComponent();
        return Component;
    }

    // Bot: An empty actor claiming shapes nothing stands in for: FFX stops drawing them and nothing takes their place.
    AActor* SpawnHost(ULevel& Level)
    {
        FActorSpawnParameters Params;
        Params.OverrideLevel = &Level;
        AActor* Host = Level.GetWorld()->SpawnActor<AActor>(Params);
        Host->SetActorLabel(HostLabel);
        Host->SetFolderPath(HostsFolder);
        return Host;
    }

    bool RejectMixed(const FSelectionSplit& Split)
    {
        if (!Split.bMixedRooms) return false;

        FFXEditorNotify::Show(TEXT("The selected proxies span two rooms; an actor stands in for one room's shapes."), false);
        return true;
    }

    void OnClaim()
    {
        const FSelectionSplit Split = SplitSelection();
        if (Split.ShapeNames.IsEmpty() || RejectMixed(Split)) return;

        ULevel* Level = TargetLevel(Split);
        if (!Level) return;

        const FScopedTransaction Transaction(INVTEXT("Replace FFX Shapes"));
        TArray<AActor*> Claimants = Split.Art;
        if (Claimants.IsEmpty()) Claimants.Add(SpawnHost(*Level));

        for (AActor* Actor : Claimants)
        {
            UFFXRoomReplacementComponent* Component = ComponentOn(*Actor);
            if (!Component->ShapeNames.IsEmpty() && Component->LevelName != Split.LevelName)
            {
                FFXEditorNotify::Show(FString::Printf(TEXT("%s stands in for shapes of %s, not %s."),
                                       *Actor->GetActorLabel(), *Component->LevelName, *Split.LevelName), false);
                continue;
            }
            Component->Modify();
            Component->LevelName = Split.LevelName;
            for (const FString& Shape : Split.ShapeNames) Component->ShapeNames.AddUnique(Shape);
        }

        FFXEditorNotify::Show(FString::Printf(TEXT("%d actor(s) stand in for %d FFX shape(s); save the level to apply it"),
                               Claimants.Num(), Split.ShapeNames.Num()), true);
    }

    void OnRelease()
    {
        const FSelectionSplit Split = SplitSelection();
        if (Split.ShapeNames.IsEmpty() || RejectMixed(Split)) return;

        ULevel* Level = TargetLevel(Split);
        if (!Level) return;

        const FScopedTransaction Transaction(INVTEXT("Stop Replacing FFX Shapes"));
        for (UFFXRoomReplacementComponent* Component : ComponentsIn(*Level))
        {
            if (Component->LevelName != Split.LevelName) continue;
            Component->Modify();
            Component->ShapeNames.RemoveAll([&Split](const FString& Shape) { return Split.ShapeNames.Contains(Shape); });
        }
        FFXEditorNotify::Show(FString::Printf(TEXT("Nothing in this level stands in for %d shape(s) now; save the level to apply it"),
                               Split.ShapeNames.Num()), true);
    }

    void RegisterReplacementActionsMenus()
    {
        const FToolMenuOwnerScoped OwnerScoped(ReplacementActionsOwnerName);

        UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.ActorContextMenu");

        Menu->AddDynamicSection("FFXReplacement", FNewToolMenuDelegate::CreateLambda([](UToolMenu* InMenu)
        {
            if (SplitSelection().ShapeNames.IsEmpty()) return;

            FToolMenuSection& Section = InMenu->AddSection("FFXReplacement", INVTEXT("FFX Replacement"));
            Section.AddMenuEntry(
                "FFXReplaceShapes",
                INVTEXT("Replace FFX Shapes"),
                INVTEXT("The selected actors stand in for the selected proxies' FFX shapes, through their FFX Replacement component; with only proxies selected, an empty actor claims them so FFX stops drawing them."),
                FSlateIcon(),
                FUIAction(FExecuteAction::CreateStatic(&OnClaim)));
            Section.AddMenuEntry(
                "FFXStopReplacingShapes",
                INVTEXT("Stop Replacing FFX Shapes"),
                INVTEXT("Takes the selected proxies' shapes off every FFX Replacement in this level; FFX draws them again once the level is saved."),
                FSlateIcon(),
                FUIAction(FExecuteAction::CreateStatic(&OnRelease)));
        }));
    }
}

void FFXRoomReplacementActions::Register()
{
    ReplacementActionsStartupHandle = UToolMenus::RegisterStartupCallback(
        FSimpleMulticastDelegate::FDelegate::CreateStatic(&RegisterReplacementActionsMenus));
}

void FFXRoomReplacementActions::Unregister()
{
    UToolMenus::UnRegisterStartupCallback(ReplacementActionsStartupHandle);

    if (UToolMenus* Menus = UToolMenus::TryGet())
    {
        Menus->UnregisterOwner(ReplacementActionsOwnerName);
    }
}

#endif
