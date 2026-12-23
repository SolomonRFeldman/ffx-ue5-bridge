#pragma once

#include "CoreMinimal.h"

class FFXInstall;

// Bot: Fahrenheit's load order in an FFX install, where each line names a mod to load, a blank one included.
class FFXFahrenheitLoadOrder
{
public:
    // Bot: Adds ffx-ue5-bridge if it isn't listed, leaving the other mods' lines as they are. False if the file can't be read or written.
    static bool EnsureModListed(const FFXInstall& Install);
};
