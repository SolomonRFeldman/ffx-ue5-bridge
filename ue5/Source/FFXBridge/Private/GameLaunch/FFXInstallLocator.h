#pragma once

#include "CoreMinimal.h"

class FFXInstall;

// Bot: Finds Fahrenheit, then the FFX it plays: the Path to Game set in its launcher.
// -FahrenheitDirectory= names a Fahrenheit, for the harness.
class FFXInstallLocator
{
public:
    static FFXInstall Locate();

private:
    static FString LocateFahrenheit();
    static FString PathToGame(const FFXInstall& Install);
    static FString FahrenheitInCheckout();
};
