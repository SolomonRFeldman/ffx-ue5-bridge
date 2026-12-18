#include "GameLaunch/FFXInstallCheck.h"

#include "GameLaunch/FFXInstall.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "FFXInstallCheck"

namespace
{
    constexpr const TCHAR* FahrenheitInstallGuide = TEXT("https://github.com/fahrenheit-crew/fahrenheit/blob/main/docs/guides/guide-install.md");
}

FText FFXInstallCheck::NotFound()
{
    return LOCTEXT("NotFound", "FINAL FANTASY X/X-2 HD Remaster wasn't found.\nInstall it through Steam, or start the game with -FFXGameDirectory=\"<its folder>\".");
}

TOptional<FText> FFXInstallCheck::FirstProblem(const FFXInstall& Install)
{
    const FText Directory = FFXInstall::Shown(Install.Directory());

    if (!FPaths::FileExists(Install.FfxExe()))
        return FText::Format(LOCTEXT("NoFfx", "FFX.exe isn't in {0}.\nPoint -FFXGameDirectory at the FINAL FANTASY X/X-2 HD Remaster folder."), Directory);

    if (!FPaths::FileExists(Install.Stage0()))
        return FText::Format(LOCTEXT("NoFahrenheit", "Fahrenheit isn't installed in {0}.\nInstall it following its guide: {1}"), Directory, FText::FromString(FahrenheitInstallGuide));

    if (!FPaths::FileExists(Install.ModDll()))
        return FText::Format(LOCTEXT("NoMod", "The {0} mod isn't installed.\nPut it in {1}."), FText::FromString(FFXInstall::ModName),
                             FFXInstall::Shown(FPaths::GetPath(Install.ModDll())));

    if (!ListedInLoadOrder(Install))
        return FText::Format(LOCTEXT("NotInLoadOrder", "{0} isn't in Fahrenheit's load order.\nAdd a line reading {0} to {1}."), FText::FromString(FFXInstall::ModName),
                             FFXInstall::Shown(Install.LoadOrder()));

    return {};
}

// Bot: Fahrenheit loads each line of loadorder as a mod name, exactly as written.
bool FFXInstallCheck::ListedInLoadOrder(const FFXInstall& Install)
{
    TArray<FString> Lines;
    if (!FFileHelper::LoadFileToStringArray(Lines, *Install.LoadOrder())) return false;
    return Lines.Contains(FFXInstall::ModName);
}

#undef LOCTEXT_NAMESPACE
