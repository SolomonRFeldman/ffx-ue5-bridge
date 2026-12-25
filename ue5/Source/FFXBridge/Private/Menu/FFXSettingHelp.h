#pragma once

#include "CoreMinimal.h"

struct FFFXSettingDefinition;

// Bot: The sentence the plain settings menu shows while a setting is selected. Core's settings and the keys have the menu's
// own words, since another menu would have its own; a mod's setting has its Description, which may be empty.
namespace FFXSettingHelp
{
    FText Of(const FFFXSettingDefinition& Definition);
}
