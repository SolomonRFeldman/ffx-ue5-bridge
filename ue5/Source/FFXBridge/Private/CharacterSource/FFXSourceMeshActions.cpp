#include "CharacterSource/FFXSourceMeshActions.h"

#if WITH_EDITOR

#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "CharacterSource/FFXSourceCatalog.h"
#include "CharacterSource/FFXSourceNaming.h"
#include "ContentBrowserMenuContexts.h"
#include "ContentBrowserModule.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "FFXEditorNotify.h"
#include "IContentBrowserSingleton.h"
#include "Misc/PackageName.h"
#include "Rig/IKRigDefinition.h"
#include "RigEditor/IKRigController.h"
#include "RigEditor/IKRigDefinitionFactory.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "ToolMenus.h"

namespace
{
    const FName MeshActionsOwner(TEXT("FFXSourceMeshActions"));
    FDelegateHandle SourceMeshActionsStartupHandle;

    bool IsInSourceLibrary(const FString& PackagePath)
    {
        return PackagePath == FFXSourceNaming::Root || PackagePath.StartsWith(FString(FFXSourceNaming::Root) + TEXT("/"));
    }

    // Bot: Empty when the user cancels.
    FString AskRigObjectPath(const USkeletalMesh& Mesh)
    {
        FString ModelName = Mesh.GetName();
        ModelName.RemoveFromStart(TEXT("SKM_"));

        FSaveAssetDialogConfig Config;
        Config.DialogTitleOverride = INVTEXT("Save IK Rig (outside /Game/FFXSource)");
        Config.DefaultPath         = TEXT("/Game");
        Config.DefaultAssetName    = TEXT("IK_") + ModelName;
        Config.AssetClassNames.Add(UIKRigDefinition::StaticClass()->GetClassPathName());
        return FModuleManager::LoadModuleChecked<FContentBrowserModule>(TEXT("ContentBrowser")).Get().CreateModalSaveAssetDialog(Config);
    }

    // Bot: Error names the first pelvis or chain the rig refused.
    bool AddRigChains(const UIKRigController& Controller, const FFFXRigChains& Rig, FString& Error)
    {
        if (!Rig.Pelvis.IsNone() && !Controller.SetRetargetRoot(Rig.Pelvis))
        {
            Error = FString::Printf(TEXT("pelvis %s"), *Rig.Pelvis.ToString());
            return false;
        }
        for (const FFFXRigChain& Chain : Rig.Chains)
        {
            if (Controller.AddRetargetChain(Chain.Name, Chain.Start, Chain.End, NAME_None) != Chain.Name)
            {
                Error = FString::Printf(TEXT("chain %s (%s -> %s)"), *Chain.Name.ToString(), *Chain.Start.ToString(), *Chain.End.ToString());
                return false;
            }
        }
        return true;
    }

    void CreateRig(USkeletalMesh* Mesh)
    {
        FFFXSourceModel Model;
        FFFXSourceModel::FromFolder(FPackageName::GetLongPackagePath(Mesh->GetPackage()->GetName()), Model);
        const TSubclassOf<UFFXSkeletonProfile> Profile = FFXSourceCatalog::MountedProfile(Model.Path);

        const FString ObjectPath = AskRigObjectPath(*Mesh);
        if (ObjectPath.IsEmpty()) return;

        const FString PackageName = FPackageName::ObjectPathToPackageName(ObjectPath);
        const FString Folder = FPackageName::GetLongPackagePath(PackageName);
        if (IsInSourceLibrary(Folder))
        {
            FFXEditorNotify::Show(FString::Printf(TEXT("%s is never saved. Pick a folder outside it."), FFXSourceNaming::Root), false);
            return;
        }

        UIKRigDefinition* Rig = UIKRigDefinitionFactory::CreateNewIKRigAsset(Folder, FPackageName::GetShortName(PackageName));
        UIKRigController::GetController(Rig)->SetSkeletalMesh(Mesh);
        FString Error;
        const UFFXSkeletonProfile* ProfileObject = Profile.GetDefaultObject();
        if (!AddRigChains(*UIKRigController::GetController(Rig), ProfileObject->GetRigChains(), Error))
        {
            FFXEditorNotify::Show(FString::Printf(TEXT("%s: the %s profile's %s doesn't fit this mesh, so the rig was left unfinished."),
                                                  *Rig->GetName(), *ProfileObject->GetProfileName(), *Error), false);
        }
        GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Rig);
    }

    void AddCreateRigEntry(UToolMenu* Menu)
    {
        const UContentBrowserAssetContextMenuContext* Context = Menu->FindContext<UContentBrowserAssetContextMenuContext>();
        if (!Context || Context->SelectedAssets.Num() != 1) return;

        const FAssetData Asset = Context->SelectedAssets[0];
        if (!IsInSourceLibrary(Asset.PackagePath.ToString())) return;

        FToolMenuSection& Section = Menu->FindOrAddSection(TEXT("FFXSource"), INVTEXT("FFX"));
        Section.AddMenuEntry(
            TEXT("CreateSourceIKRig"),
            INVTEXT("Create IK Rig..."),
            INVTEXT("Creates an IK Rig on this mesh, with its skeleton profile's retarget chains, in a folder you pick. One rig works for every model mounted on the same profile."),
            FSlateIcon(),
            FUIAction(FExecuteAction::CreateLambda([Asset]()
            {
                if (USkeletalMesh* Mesh = Cast<USkeletalMesh>(Asset.GetAsset())) CreateRig(Mesh);
            })));
    }
}

void FFXSourceMeshActions::Register()
{
    SourceMeshActionsStartupHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateLambda([]()
    {
        const FToolMenuOwnerScoped OwnerScoped(MeshActionsOwner);
        UToolMenus::Get()->ExtendMenu(TEXT("ContentBrowser.AssetContextMenu.SkeletalMesh"))
            ->AddDynamicSection(TEXT("FFXSourceMeshDynamic"), FNewToolMenuDelegate::CreateStatic(&AddCreateRigEntry));
    }));
}

void FFXSourceMeshActions::Unregister()
{
    UToolMenus::UnRegisterStartupCallback(SourceMeshActionsStartupHandle);
    if (UToolMenus* Menus = UToolMenus::TryGet()) Menus->UnregisterOwner(MeshActionsOwner);
}

#endif
