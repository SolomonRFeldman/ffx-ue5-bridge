#pragma once

#include "CoreMinimal.h"

class FFXDataArchive;
class FFXInstall;

// Bot: Finds Fahrenheit, then the FFX it plays: the Path to Game set in its launcher.
// -FahrenheitDirectory= names a Fahrenheit, for the harness.
class FFXInstallLocator
{
public:
    static FFXInstall Locate();

    // Bot: The data archive of the FFX it plays. Null, with the reason logged, when it can't be read.
    static TUniquePtr<FFXDataArchive> OpenDataArchive();

private:
    static FString LocateFahrenheit();
    static FString PathToGame(const FFXInstall& Install);
    static FString FahrenheitInCheckout();
};
