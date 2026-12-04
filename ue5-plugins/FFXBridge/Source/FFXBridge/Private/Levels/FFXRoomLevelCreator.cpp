#include "Levels/FFXRoomLevelCreator.h"

#if WITH_EDITOR

#include "Editor.h"
#include "FFXEditorNotify.h"
#include "FileHelpers.h"
#include "Levels/FFXRoomLevelNaming.h"
#include "Misc/PackageName.h"

void FFXRoomLevelCreator::CreateAndOpen(const FString& FFXLevelName, const FString& MountRoot)
{
    const FString PackageName = FFXRoomLevelNaming::PackageName(MountRoot, FFXLevelName);
    if (PackageName.IsEmpty())
    {
        FFXEditorNotify::Show(FString::Printf(TEXT("FFX's room %s isn't <kind>/<area>/<folder>; no level made."), *FFXLevelName), false);
        return;
    }

    FString FileName;
    if (!FPackageName::TryConvertLongPackageNameToFilename(PackageName, FileName, FPackageName::GetMapPackageExtension()))
    {
        FFXEditorNotify::Show(FString::Printf(TEXT("%s has no content folder mounted; no level made."), *MountRoot), false);
        return;
    }

    const UWorld* Open = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if (Open && Open->GetOutermost()->GetName() == PackageName)
    {
        FFXEditorNotify::Show(FString::Printf(TEXT("%s is already open."), *PackageName), true);
        return;
    }

    if (!FEditorFileUtils::SaveDirtyPackages(/*bPromptUserToSave*/ true, /*bSaveMapPackages*/ true, /*bSaveContentPackages*/ false))
        return;

    if (FPackageName::DoesPackageExist(PackageName))
    {
        UEditorLoadingAndSavingUtils::LoadMap(FileName);
        FFXEditorNotify::Show(FString::Printf(TEXT("%s already exists; opened it."), *PackageName), true);
        return;
    }

    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(/*bSaveExistingMap*/ false);
    if (!World || !UEditorLoadingAndSavingUtils::SaveMap(World, PackageName))
    {
        FFXEditorNotify::Show(FString::Printf(TEXT("Couldn't create %s."), *PackageName), false);
        return;
    }
    FFXEditorNotify::Show(FString::Printf(TEXT("Created %s for %s."), *PackageName, *FFXLevelName), true);
}

#endif
