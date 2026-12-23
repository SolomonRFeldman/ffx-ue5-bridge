#pragma once

#include "CoreMinimal.h"

class FCodeModLog;
class FGameSymbolTable;

/** Bot: While a load runs, points each mod DLL's imports from the game at the game's own functions, inside Windows'
 *  loader: after it binds the DLL's other imports and before any of the DLL's code runs. A DLL it can't fully bind is
 *  logged at once, since a call through an unbound import crashes the game. */
class FImportRebinder
{
public:
    FImportRebinder(const FGameSymbolTable& InSymbols, const TSet<FString>& InModDllPaths, const FCodeModLog& InLog);

    template<typename FLoad>
    void During(FLoad&& Load)
    {
        Register();
        Load();
        Unregister();
    }

    int32 NumRebound() const { return Rebound; }
    bool FullyBound(const FString& DllPath) const { return FullyBoundDlls.Contains(DllPath); }

private:
    struct FDllLoadedNotification;

    static void __stdcall OnDllLoaded(unsigned long Reason, const FDllLoadedNotification* Notification, void* Context);
    void Rebind(const FString& DllPath, void* DllBase);
    void ReportUnbound(const FString& DllPath, const FString& What);
    void Register();
    void Unregister();

    const FGameSymbolTable& Symbols;
    const TSet<FString>& ModDllPaths;
    const FCodeModLog& Log;
    void* Cookie = nullptr;
    int32 Rebound = 0;
    TSet<FString> FullyBoundDlls;
};
