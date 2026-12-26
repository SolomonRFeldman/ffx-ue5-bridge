#pragma once

#include "CoreMinimal.h"
#include "FFXSceneIdentity.generated.h"

// Bot: The channel ffx.scene: the scene FFX has installed. LevelName ("map/bsil/bsil05", "btlmap/bsil/bsil05_a") is FFX's
// own name for it and is the key; DisplayName is the location name FFX shows, for readability only.
// bScriptTakeover is whether a field script holds the player: a scene, a talk or a chest; never in battle.
USTRUCT()
struct FFFXSceneIdentity
{
    GENERATED_BODY()

    UPROPERTY() FString LevelName;
    UPROPERTY() FString DisplayName;
    UPROPERTY() bool bScriptTakeover = false;

    // Bot: "<kind>/<area>/<folder>" -> parts.
    static bool ParseAreaAndFolder(const FString& LevelName, FString& OutArea, FString& OutFolder);
};
