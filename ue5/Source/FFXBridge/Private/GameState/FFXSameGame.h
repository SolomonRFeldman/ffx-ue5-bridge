#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXSessionSubsystem.h"

// Bot: Tells changes the player made from those of a game that starts, which is the session's to tell of, alone.
class FFFXSameGame
{
public:
    // Bot: Call it once each update. False while a game loads or begins, in the update it is in, and on the title screens.
    bool Follow(const UFFXSessionSubsystem& Session)
    {
        const bool bStarted = GamesStarted != Session.GetGamesStarted();
        GamesStarted = Session.GetGamesStarted();
        return !bStarted && !Session.IsGameStarting() && Session.IsInPlay();
    }

private:
    uint32 GamesStarted = 0;
};
