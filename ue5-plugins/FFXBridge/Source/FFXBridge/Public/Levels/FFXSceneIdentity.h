#pragma once

#include "CoreMinimal.h"
#include "FFXSharedMemoryChannel.h"

// Bot: One consistent sample of the scene identity the mod publishes on FFX_UE5_Scene. LevelName
// ("map/bsil/bsil05", "btlmap/bsil/bsil05_a") is FFX's own name for the scene it installed and is
// the key; DisplayName is the location name FFX shows, for readability only.
// bScriptTakeover is whether a field script holds the player: a scene, a talk or a chest; never in battle.
struct FFXBRIDGE_API FFXSceneIdentity
{
    FString LevelName;
    FString DisplayName;
    bool bScriptTakeover = false;
};

// Bot: Seqlock reader for the FFX_UE5_Scene shared memory section. Decodes only when the publisher
// bumps the version; every poll returns the sample standing at that moment.
class FFXBRIDGE_API FFXSceneIdentityReader
{
public:
    bool Poll(FFXSceneIdentity& Out);

    // Bot: "<kind>/<area>/<folder>" -> parts.
    static bool ParseAreaAndFolder(const FString& LevelName, FString& OutArea, FString& OutFolder);

private:
    void ReadSample();

    FFXSharedMemoryChannel Channel;
    FFXSceneIdentity Sample;
    uint32 SampleVersion = 0;
};

constexpr TCHAR FFX_SCENE_IDENTITY_MEMORY_NAME[] = TEXT("FFX_UE5_Scene");
constexpr int32 FFX_SCENE_IDENTITY_MEMORY_SIZE = 1024;

namespace FFXSceneIdentityOffsets
{
    constexpr int32 Version     = 0;
    constexpr int32 LevelLength = 4;
    constexpr int32 NameLength  = 6;
    constexpr int32 ScriptTakeover = 8;
    constexpr int32 Text        = 12;
}
