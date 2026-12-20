#include "GameLaunch/FFXFahrenheitLoadOrder.h"

#include "GameLaunch/FFXInstall.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

bool FFXFahrenheitLoadOrder::EnsureModListed(const FFXInstall& Install)
{
    const FString File = Install.LoadOrder();

    FString Text;
    if (FPaths::FileExists(File) && !FFileHelper::LoadFileToString(Text, *File)) return false;

    TArray<FString> Mods;
    Text.ParseIntoArrayLines(Mods, false);
    if (Mods.Contains(FFXInstall::ModName)) return true;

    const bool bNeedsNewLine = !Text.IsEmpty() && !Text.EndsWith(TEXT("\n"));
    const FString Added = (bNeedsNewLine ? TEXT("\r\n") : TEXT("")) + FString(FFXInstall::ModName);
    if (!FFileHelper::SaveStringToFile(Added, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append))
        return false;

    UE_LOG(LogTemp, Log, TEXT("FFXBridge: added %s to Fahrenheit's load order, %s"), FFXInstall::ModName, *File);
    return true;
}
