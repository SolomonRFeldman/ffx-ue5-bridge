#pragma once

#include "CoreMinimal.h"

class FFXInstall;

// Bot: The read-only checks before FFX is launched: what the player installs themselves, each failing with what's wrong and how to fix it.
class FFXInstallCheck
{
public:
    static TOptional<FText> FirstProblem(const FFXInstall& Install);

    static FText NotFound();

private:
    static bool ListedInLoadOrder(const FFXInstall& Install);
};
