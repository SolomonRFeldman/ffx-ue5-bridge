#include "Logs/FFXLogFile.h"

#include "HAL/FileManager.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY(LogFFXBridge);

FFFXLogFile::FFFXLogFile(const TCHAR* FileName)
    : FilePath(FPaths::Combine(FPaths::ProjectLogDir(), FileName))
{
    IFileManager::Get().Delete(*FilePath, false, true, true);
}

void FFFXLogFile::Info(const FString& Line) const
{
    UE_LOG(LogFFXBridge, Display, TEXT("%s"), *Line);
    Append(TEXT("Info"), Line);
}

void FFFXLogFile::Warning(const FString& Line) const
{
    UE_LOG(LogFFXBridge, Warning, TEXT("%s"), *Line);
    Append(TEXT("Warning"), Line);
}

void FFFXLogFile::Error(const FString& Line) const
{
    UE_LOG(LogFFXBridge, Error, TEXT("%s"), *Line);
    Append(TEXT("Error"), Line);
}

void FFFXLogFile::Append(const TCHAR* Severity, const FString& Line) const
{
    const FString Entry = FString::Printf(TEXT("[%s] %s: %s%s"), *FDateTime::UtcNow().ToString(TEXT("%H:%M:%S.%s")), Severity, *Line, LINE_TERMINATOR);
    FFileHelper::SaveStringToFile(Entry, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}
