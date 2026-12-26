#pragma once

#include "CoreMinimal.h"

class UWorld;

// Bot: Saves the game's picture, without menus or black bars, in "FFX UE5 Bridge" in the player's Pictures folder.
namespace FFXScreenshot
{
    // Bot: As Windows writes it, or empty where there is no Pictures folder.
    FString Folder();

    // Bot: Tells OnDone whether the file is there, once this frame's picture is written.
    void Take(const UWorld& World, TFunction<void(bool bSaved)> OnDone);
}
