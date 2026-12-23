#include "GameLaunch/FFXInstallCheck.h"

#include "GameLaunch/FFXInstall.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "FFXInstallCheck"

namespace
{
    constexpr const TCHAR* FahrenheitInstallGuide = TEXT("https://github.com/fahrenheit-crew/fahrenheit/blob/main/docs/guides/guide-install.md");

    // Bot: Each line of Fahrenheit's load order names a mod to load.
    bool LoadsMod(const FFXInstall& Install)
    {
        TArray<FString> Mods;
        return FFileHelper::LoadFileToStringArray(Mods, *Install.LoadOrder()) && Mods.Contains(FFXInstall::ModName);
    }
}

TOptional<FText> FFXInstallCheck::FirstProblem(const FFXInstall& Install)
{
    if (!FPaths::FileExists(Install.Stage0()) && GIsEditor)
        return LOCTEXT("NoFahrenheitInEditor", "Fahrenheit wasn't found.\nRun build.ps1 in this project's repo, then press Play again.");

    if (!FPaths::FileExists(Install.Stage0()))
        return FText::Format(LOCTEXT("NoFahrenheit", "Fahrenheit wasn't found.\nInstall it following its guide, {0}, then install this mod with its launcher and play from there."),
                             FText::FromString(FahrenheitInstallGuide));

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

TOptional<FText> FFXInstallCheck::FirstLaunchProblem(const FFXInstall& Install)
{
    if (TOptional<FText> Problem = FirstProblem(Install)) return Problem;

    if (!LoadsMod(Install))
        return FText::Format(LOCTEXT("ModOff", "The FFX-UE5 Bridge mod isn't enabled in Fahrenheit.\nRun its launcher, fhstart.exe in {0}, enable the mod and play from there."),
                             FFXInstall::Shown(Install.Fahrenheit()));

    return {};
}

#undef LOCTEXT_NAMESPACE
