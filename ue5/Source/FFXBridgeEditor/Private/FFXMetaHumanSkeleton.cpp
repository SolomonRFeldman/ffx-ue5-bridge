#include "FFXMetaHumanSkeleton.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "BlueprintCompilationManager.h"
#include "FFXMetaHumanFolders.h"
#include "ObjectTools.h"
#include "UObject/Package.h"
#include "UObject/UObjectIterator.h"

namespace
{
    // Bot: Every asset loaded from these folders, saved or not.
    TSet<UObject*> AssetsIn(TConstArrayView<FString> Folders)
    {
        TSet<UObject*> Assets;
        for (TObjectIterator<UPackage> Package; Package; ++Package)
        {
            const FString Name = Package->GetName();
            if (!Folders.ContainsByPredicate([&Name](const FString& Folder) { return Name.StartsWith(Folder + TEXT("/")); })) continue;
            ForEachObjectWithPackage(*Package, [&Assets](UObject* Object)
            {
                if (Object->IsAsset()) Assets.Add(Object);
                return true;
            }, EGetObjectsFlags::None);
        }
        return Assets;
    }
}

void FFFXMetaHumanSkeleton::SetCommonPath(const FString& InCommonFolderPath)
{
    CommonFolder = InCommonFolderPath;
}

void FFFXMetaHumanSkeleton::PostDuplicateDependencies(const FString& AssetBuildPath, TNotNull<UMetaHumanInstance*> CharacterInstance)
{
    USkeleton* Plain = FindObject<USkeleton>(nullptr, *PathIn(CommonFolder));
    USkeleton* Project = LoadObject<USkeleton>(nullptr, *PathIn(FFXMetaHumanFolders::ProjectCommon));
    if (!Project)
    {
        UE_LOG(LogTemp, Error, TEXT("[metahuman] %s isn't there, so this MetaHuman keeps Epic's plain skeleton; run ue5-tools/generate-content.ps1"),
               *PathIn(FFXMetaHumanFolders::ProjectCommon));
        return;
    }
    if (!Plain || Plain == Project) return;

    TSet<UObject*> Users = AssetsIn({ CommonFolder, AssetBuildPath });
    Users.Remove(Plain);
    TArray<UObject*> Replaced = { Plain };
    ObjectTools::ForceReplaceReferences(Project, Replaced, Users);
    for (UObject* User : Users)
    {
        if (UAnimBlueprint* Blueprint = Cast<UAnimBlueprint>(User))
        {
            FBlueprintCompilationManager::CompileSynchronously(FBPCompileRequest(Blueprint, EBlueprintCompileOptions::SkipGarbageCollection, nullptr));
        }
    }
    Discard(*Plain);
}

FString FFFXMetaHumanSkeleton::PathIn(const FString& CommonFolder)
{
    return CommonFolder / TEXT("Female/Medium/NormalWeight/Body/metahuman_base_skel.metahuman_base_skel");
}

// Bot: Creator's build holds off garbage collection, so the copy can't be deleted as an asset is; unsaved, it only has to leave its
// package.
void FFFXMetaHumanSkeleton::Discard(USkeleton& Skeleton)
{
    UPackage* Package = Skeleton.GetPackage();
    FAssetRegistryModule::AssetDeleted(&Skeleton);
    Skeleton.ClearFlags(RF_Public | RF_Standalone);
    Skeleton.Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
    Package->SetDirtyFlag(false);
}
