#include "PhotoMode/FFXScreenshot.h"

#include "Display/FFXScreenAspect.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <shlobj.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace
{
    FString PicturesFolder()
    {
        PWSTR Path = nullptr;
        const HRESULT Result = SHGetKnownFolderPath(FOLDERID_Pictures, KF_FLAG_DEFAULT, nullptr, &Path);
        const FString Folder = SUCCEEDED(Result) ? FString(Path) : FString();
        CoTaskMemFree(Path);
        return Folder;
    }

    // Bot: UE5 adds the extension: .exr for an HDR screen's picture.
    bool IsSaved(const FString& File)
    {
        return FPaths::FileExists(File + TEXT(".png")) || FPaths::FileExists(File + TEXT(".exr"));
    }

    void Finish(const FString& File, bool bSaved, const TFunction<void(bool)>& OnDone)
    {
        if (!bSaved) UE_LOG(LogTemp, Error, TEXT("FFXBridge: the screenshot couldn't be saved as '%s'."), *File);
        OnDone(bSaved);
    }
}

void FFXScreenshot::Take(const UWorld& World, TFunction<void(bool bSaved)> OnDone)
{
    const UGameViewportClient* GameViewport = World.GetGameViewport();
    const FString Pictures = PicturesFolder();
    const FString Folder = Pictures / TEXT("FFX UE5 Bridge");
    const FString File = Folder / FDateTime::Now().ToString(TEXT("%Y-%m-%d %H-%M-%S-%s"));
    if (!GameViewport || !GameViewport->Viewport || Pictures.IsEmpty() || !IFileManager::Get().MakeDirectory(*Folder, true))
    {
        Finish(File, false, OnDone);
        return;
    }

    const TSharedRef<FDelegateHandle> Processed = MakeShared<FDelegateHandle>();
    *Processed = FScreenshotRequest::OnScreenshotRequestProcessed().AddLambda([Processed, File, OnDone = MoveTemp(OnDone)]
    {
        const FDelegateHandle Handle = *Processed;
        Finish(File, IsSaved(File), OnDone);
        FScreenshotRequest::OnScreenshotRequestProcessed().Remove(Handle);
    });

    const FViewport& Viewport = *GameViewport->Viewport;
    constexpr bool bShowUI = false;
    constexpr bool bAddSuffix = false;
    FScreenshotRequest::RequestScreenshot(File, bShowUI, bAddSuffix, Viewport.GetSceneHDREnabled(), FFXScreenAspect::FitInside(Viewport.GetSizeXY()));
}
