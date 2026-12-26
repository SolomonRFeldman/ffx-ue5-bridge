#include "GameLaunch/FFXCheckoutMods.h"

#include "GameLaunch/FFXInstall.h"
#include "GameLaunch/FFXInstallLocator.h"
#include "HAL/PlatformProcess.h"

FString FFXCheckoutMods::Install(const FFXInstall& Install)
{
    if (Install.Fahrenheit().IsEmpty()) return FString();

    if (!FPaths::IsSamePath(Install.Fahrenheit(), FFXInstallLocator::FahrenheitInCheckout()))
    {
        UE_LOG(LogTemp, Warning, TEXT("FFXBridge: %s isn't this checkout's Fahrenheit, so this project's mods weren't installed in it"), *Install.Fahrenheit());
        return FString();
    }

    const FString Script = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectDir(), TEXT("../install-mod.ps1")));
    const FString Arguments = FString::Printf(
        TEXT("-NoProfile -ExecutionPolicy Bypass -Command \"try { & '%s'; exit $LASTEXITCODE } catch { [Console]::Error.WriteLine($_.Exception.Message); exit 1 }\""),
        *Script.Replace(TEXT("'"), TEXT("''")));

    int32 ExitCode = 0;
    FString Output, Errors;
    if (!FPlatformProcess::ExecProcess(TEXT("pwsh.exe"), *Arguments, &ExitCode, &Output, &Errors)) return TEXT("PowerShell 7 (pwsh) couldn't be started");

    Output.TrimEndInline();
    if (!Output.IsEmpty()) UE_LOG(LogTemp, Log, TEXT("FFXBridge: %s"), *Output);
    if (ExitCode == 0) return FString();

    Errors.TrimStartAndEndInline();
    return Errors.IsEmpty() ? FString::Printf(TEXT("install-mod.ps1 failed (exit %d); the Output Log says why"), ExitCode) : Errors;
}
