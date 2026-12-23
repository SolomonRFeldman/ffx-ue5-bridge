#include "GameLaunch/FFXInstallCheck.h"

#include "GameLaunch/FFXInstall.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "FFXInstallCheck"

namespace
{
    constexpr const TCHAR* FahrenheitInstallGuide = TEXT("https://github.com/fahrenheit-crew/fahrenheit/blob/main/docs/guides/guide-install.md");
}

TOptional<FText> FFXInstallCheck::FirstProblem(const FFXInstall& Install)
{
    if (!FPaths::FileExists(Install.Stage0()) && GIsEditor)
        return LOCTEXT("NoFahrenheitInEditor", "Fahrenheit wasn't found.\nRun build.ps1 in this project's repo, then press Play again.");

    if (!FPaths::FileExists(Install.Stage0()))
        return FText::Format(LOCTEXT("NoFahrenheit", "Fahrenheit wasn't found.\nInstall it following its guide, {0}, and put the {1} folder, this game included, in its mods folder."),
                             FText::FromString(FahrenheitInstallGuide), FText::FromString(FFXInstall::ModName));

    if (Install.Directory().IsEmpty())
        return FText::Format(LOCTEXT("NoPathToGame", "Fahrenheit doesn't know where FINAL FANTASY X is.\nRun its launcher, fhstart.exe in {0}, and set Path to Game."),
                             FFXInstall::Shown(Install.Fahrenheit()));

    if (!FPaths::FileExists(Install.FfxExe()))
        return FText::Format(LOCTEXT("NoFfx", "FFX.exe isn't in {0}.\nSet Path to Game in Fahrenheit's settings to the FINAL FANTASY X/X-2 HD Remaster folder."),
                             FFXInstall::Shown(Install.Directory()));

    if (!FPaths::FileExists(Install.ModDll()))
        return FText::Format(LOCTEXT("NoMod", "The {0} mod isn't installed.\nPut it in {1}."), FText::FromString(FFXInstall::ModName),
                             FFXInstall::Shown(FPaths::GetPath(Install.ModDll())));

    return {};
}

#undef LOCTEXT_NAMESPACE
