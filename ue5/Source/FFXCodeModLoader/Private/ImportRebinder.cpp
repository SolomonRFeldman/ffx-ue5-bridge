#include "ImportRebinder.h"

#include "CodeModLog.h"
#include "GameSymbolTable.h"
#include "ImageImports.h"
#include "Misc/Paths.h"

#include "Windows/AllowWindowsPlatformTypes.h"
#include <winternl.h>
#include "Windows/HideWindowsPlatformTypes.h"

// Bot: ntdll's documented DLL load notification (LdrRegisterDllNotification), which the Windows SDK headers don't declare.
struct FImportRebinder::FDllLoadedNotification
{
    ULONG Flags;
    const UNICODE_STRING* FullDllName;
    const UNICODE_STRING* BaseDllName;
    void* DllBase;
    ULONG SizeOfImage;
};

namespace
{
    constexpr ULONG DllLoadedReason = 1;
    using FRegisterDllNotification = NTSTATUS(NTAPI*)(ULONG Flags, void* Callback, void* Context, void** Cookie);
    using FUnregisterDllNotification = NTSTATUS(NTAPI*)(void* Cookie);

    template<typename FFunction>
    FFunction NtdllFunction(const char* Name)
    {
        return reinterpret_cast<FFunction>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), Name)));
    }
}

FImportRebinder::FImportRebinder(const FGameSymbolTable& InSymbols, const TSet<FString>& InStandInNames, const TSet<FString>& InModDllPaths, const FCodeModLog& InLog)
    : Symbols(InSymbols)
    , StandInNames(InStandInNames)
    , ModDllPaths(InModDllPaths)
    , Log(InLog)
{
}

void FImportRebinder::Register()
{
    NtdllFunction<FRegisterDllNotification>("LdrRegisterDllNotification")(0, reinterpret_cast<void*>(&FImportRebinder::OnDllLoaded), this, &Cookie);
}

void FImportRebinder::Unregister()
{
    NtdllFunction<FUnregisterDllNotification>("LdrUnregisterDllNotification")(Cookie);
}

void __stdcall FImportRebinder::OnDllLoaded(unsigned long Reason, const FDllLoadedNotification* Notification, void* Context)
{
    if (Reason == DllLoadedReason)
    {
        const UNICODE_STRING& Path = *Notification->FullDllName;
        static_cast<FImportRebinder*>(Context)->Rebind(FString(Path.Length / sizeof(WCHAR), Path.Buffer), Notification->DllBase);
    }
}

void FImportRebinder::Rebind(const FString& DllPath, void* DllBase)
{
    FString NormalizedPath = DllPath;
    FPaths::NormalizeFilename(NormalizedPath);
    if (!ModDllPaths.Contains(NormalizedPath))
    {
        return;
    }

    bool bAllBound = true;
    const FImageImports Imports(DllBase);
    const bool bWritable = Imports.WithWritableAddressTable([this, &Imports, &NormalizedPath, &bAllBound]()
    {
        Imports.ForEach([this, &NormalizedPath, &bAllBound](const char* DllName, const char* FunctionName, ULONGLONG& Slot)
        {
            if (!StandInNames.Contains(ANSI_TO_TCHAR(DllName)))
            {
                return;
            }
            if (void* Address = Symbols.Find(FunctionName))
            {
                Slot = reinterpret_cast<ULONGLONG>(Address);
                ++Rebound;
            }
            else
            {
                bAllBound = false;
                ReportUnbound(NormalizedPath, FString::Printf(TEXT("%hs!%hs"), DllName, FunctionName));
            }
        });
    });
    if (!bWritable)
    {
        bAllBound = false;
        ReportUnbound(NormalizedPath, TEXT("its import table couldn't be made writable, so all of its calls"));
    }
    if (bAllBound)
    {
        FullyBoundDlls.Add(NormalizedPath);
    }
}

void FImportRebinder::ReportUnbound(const FString& DllPath, const FString& What)
{
    Log.Error(FString::Printf(TEXT("%s: left bound to a stand-in, which ends the game if called: %s"), *FPaths::GetCleanFilename(DllPath), *What));
}
