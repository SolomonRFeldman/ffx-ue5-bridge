#include "CodeModLog.h"

#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY(LogCodeMods);

FCodeModLog::FCodeModLog()
    : FilePath(FPaths::Combine(FPaths::ProjectLogDir(), TEXT("CodeMods.log")))
{
    IFileManager::Get().Delete(*FilePath, false, true, true);
}

void FCodeModLog::Info(const FString& Line) const
{
    UE_LOG(LogCodeMods, Display, TEXT("%s"), *Line);
    Append(TEXT("Info"), Line);
}

void FCodeModLog::Error(const FString& Line) const
{
    UE_LOG(LogCodeMods, Error, TEXT("%s"), *Line);
    Append(TEXT("Error"), Line);
}

void FCodeModLog::Append(const TCHAR* Severity, const FString& Line) const
{
    const FString Entry = FString::Printf(TEXT("[%s] %s: %s%s"), *FDateTime::UtcNow().ToString(TEXT("%H:%M:%S.%s")), Severity, *Line, LINE_TERMINATOR);
    FFileHelper::SaveStringToFile(Entry, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}
