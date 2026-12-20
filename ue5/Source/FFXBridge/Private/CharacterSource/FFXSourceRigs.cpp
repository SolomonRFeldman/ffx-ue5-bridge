#include "CharacterSource/FFXSourceRigs.h"

#if WITH_EDITOR

#include "CharacterSource/FFXSourceLibrary.h"
#include "CharacterSource/FFXSourceNaming.h"
#include "Editor.h"
#include "Engine/SkeletalMesh.h"
#include "Rig/IKRigDefinition.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "UObject/ObjectSaveContext.h"
#include "UObject/Package.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"

namespace
{
    FDelegateHandle PreSaveHandle;
    FDelegateHandle PackageSavedHandle;
    FDelegateHandle AssetLoadedHandle;
    FDelegateHandle LibraryRefreshedHandle;

    bool IsSourceRig(const UIKRigDefinition& Rig)
    {
        return Rig.PreviewSkeletalMesh.ToSoftObjectPath().GetLongPackageName().StartsWith(FString(FFXSourceNaming::Root) + TEXT("/"));
    }

    // Bot: Written directly: UIKRigController::SetSkeletalMesh check()s the rig's solver and goal bones
    // against this copy, which a stripped rig loaded unmounted may not satisfy.
    FIKRigSkeleton& SavedSkeleton(UIKRigDefinition& Rig)
    {
        return const_cast<FIKRigSkeleton&>(Rig.GetSkeleton());
    }

    USkeletalMesh* MountedMesh(const UIKRigDefinition& Rig)
    {
        USkeletalMesh* Mesh = Cast<USkeletalMesh>(Rig.PreviewSkeletalMesh.ToSoftObjectPath().ResolveObject());
        return IsValid(Mesh) ? Mesh : nullptr;
    }

    // Bot: Keeps the bone names and parents the retarget chains refer to; drops FFX's poses and the mesh,
    // which is never saved.
    void Strip(FIKRigSkeleton& Skeleton)
    {
        Skeleton.SkeletalMesh = nullptr;
        for (TArray<FTransform>* Pose : { &Skeleton.RefPoseGlobal, &Skeleton.CurrentPoseGlobal, &Skeleton.CurrentPoseLocal })
        {
            Pose->Init(FTransform::Identity, Skeleton.BoneNames.Num());
        }
    }

    // Bot: Fills the copy from the mounted mesh, or strips it when the mesh is gone. True when it changed.
    bool Sync(UIKRigDefinition& Rig)
    {
        FIKRigSkeleton& Skeleton = SavedSkeleton(Rig);
        USkeletalMesh* Mesh = MountedMesh(Rig);
        if (Skeleton.SkeletalMesh == Mesh) return false;

        if (!Mesh)
        {
            Strip(Skeleton);
            return true;
        }

        const TArray<FName> ExcludedBones = Skeleton.ExcludedBones;
        Skeleton.SetInputSkeleton(Mesh, ExcludedBones);
        return true;
    }

    void StripBeforeSave(UObject* Object, FObjectPreSaveContext)
    {
        UIKRigDefinition* Rig = Cast<UIKRigDefinition>(Object);
        if (Rig && IsSourceRig(*Rig)) Strip(SavedSkeleton(*Rig));
    }

    void RefillAfterSave(const FString&, UPackage* Package, FObjectPostSaveContext)
    {
        ForEachObjectWithPackage(Package, [](UObject* Object)
        {
            UIKRigDefinition* Rig = Cast<UIKRigDefinition>(Object);
            if (Rig && IsSourceRig(*Rig)) Sync(*Rig);
            return true;
        }, EGetObjectsFlags::None);
    }

    void FillOnLoad(UObject* Object)
    {
        UIKRigDefinition* Rig = Cast<UIKRigDefinition>(Object);
        if (Rig && IsSourceRig(*Rig)) Sync(*Rig);
    }

    // Bot: An open rig editor keeps the skeleton it opened with, so it closes when a mount changes it.
    void SyncLoadedRigs()
    {
        UAssetEditorSubsystem* Editors = GEditor ? GEditor->GetEditorSubsystem<UAssetEditorSubsystem>() : nullptr;
        for (TObjectIterator<UIKRigDefinition> It; It; ++It)
        {
            if (IsSourceRig(**It) && Sync(**It) && Editors) Editors->CloseAllEditorsForAsset(*It);
        }
    }
}

void FFXSourceRigs::Register()
{
    PreSaveHandle          = FCoreUObjectDelegates::OnObjectPreSave.AddStatic(&StripBeforeSave);
    PackageSavedHandle     = UPackage::PackageSavedWithContextEvent.AddStatic(&RefillAfterSave);
    AssetLoadedHandle      = FCoreUObjectDelegates::OnAssetLoaded.AddStatic(&FillOnLoad);
    LibraryRefreshedHandle = FFXSourceLibrary::OnRefreshed().AddStatic(&SyncLoadedRigs);
}

void FFXSourceRigs::Unregister()
{
    FFXSourceLibrary::OnRefreshed().Remove(LibraryRefreshedHandle);
    FCoreUObjectDelegates::OnAssetLoaded.Remove(AssetLoadedHandle);
    UPackage::PackageSavedWithContextEvent.Remove(PackageSavedHandle);
    FCoreUObjectDelegates::OnObjectPreSave.Remove(PreSaveHandle);
}

#endif
