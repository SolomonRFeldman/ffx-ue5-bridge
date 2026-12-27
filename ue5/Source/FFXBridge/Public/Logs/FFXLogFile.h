#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogFFXBridge, Log, All);

// Bot: A log file of its own in Saved/Logs, begun anew each run and written in every configuration, because Shipping has no
// engine log. Its lines go to the engine log too, where there is one.
class FFXBRIDGE_API FFFXLogFile
{
public:
    explicit FFFXLogFile(const TCHAR* FileName);

    void Info(const FString& Line) const;
    void Warning(const FString& Line) const;
    void Error(const FString& Line) const;

private:
    void Append(const TCHAR* Severity, const FString& Line) const;

    FString FilePath;
};
