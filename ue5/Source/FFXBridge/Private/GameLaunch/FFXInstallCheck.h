#pragma once

#include "CoreMinimal.h"

class FFXInstall;

// Bot: Read-only checks of what the player installs and enables themselves, each failing with what's wrong and how to fix it.
class FFXInstallCheck
{
public:
    static TOptional<FText> FirstProblem(const FFXInstall& Install);
    // Bot: Also what only launching FFX needs: the mod enabled in Fahrenheit.
    static TOptional<FText> FirstLaunchProblem(const FFXInstall& Install);
};
