#pragma once

#include "CoreMinimal.h"
#include "Templates/SubclassOf.h"

class UFFXMenu;

// Bot: Which menu holds the slot: the mods' UFFXMenu Blueprints ranked by load order, else the framework's plain menu.
// Two menus from the highest mod that has one are an error, and the plain menu shows.
class FFXMenuClaims
{
public:
    static TSubclassOf<UFFXMenu> Winner();
};
