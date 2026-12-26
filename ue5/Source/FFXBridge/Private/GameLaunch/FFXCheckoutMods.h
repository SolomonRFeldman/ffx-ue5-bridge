#pragma once

#include "CoreMinimal.h"

class FFXInstall;

// Bot: What this checkout runs in FFX, its bridge and its mods' FFX sides, installed with install-mod.ps1 before the editor
// starts FFX, as another checkout's may be there. Only the checkouts' own Fahrenheit takes them; a player's is theirs to change.
class FFXCheckoutMods
{
public:
    // Bot: Waits for the mods' C# builds. Empty on success, else why it failed.
    static FString Install(const FFXInstall& Install);
};
