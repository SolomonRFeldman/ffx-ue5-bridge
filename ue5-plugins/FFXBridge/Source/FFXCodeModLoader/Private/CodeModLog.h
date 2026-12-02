#pragma once

#include "CoreMinimal.h"

DECLARE_LOG_CATEGORY_EXTERN(LogCodeMods, Log, All);

/** Bot: The loader's own log file, Saved/Logs/CodeMods.log, written in every configuration because Shipping has no engine log. */
class FCodeModLog
{
public:
    FCodeModLog();

    void Info(const FString& Line) const;
    void Error(const FString& Line) const;

private:
    void Append(const TCHAR* Severity, const FString& Line) const;

    FString FilePath;
};
