#pragma once

#include "CoreMinimal.h"

class UMetaHumanCharacter;

// Bot: Where MetaHuman Creator builds a character: its own mod, so the mod has every file the character needs and the
// project's Content only what our scripts generate.
namespace FFXMetaHumanFolders
{
    inline const TCHAR* ProjectRoot   = TEXT("/Game/MetaHumans");
    inline const TCHAR* ProjectCommon = TEXT("/Game/MetaHumans/Common");

    // Bot: Moves the build folders still at Creator's defaults into the character's mod. False if it isn't in one.
    bool UseOwnMod(UMetaHumanCharacter& Character);
}
