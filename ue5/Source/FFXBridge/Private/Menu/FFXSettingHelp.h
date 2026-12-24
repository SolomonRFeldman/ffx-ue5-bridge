#pragma once

#include "CoreMinimal.h"

struct FFFXSettingDefinition;

// Bot: The sentence the plain settings menu shows while a setting is selected. The menu's own, not the setting's, since
// another menu would have its own words. Empty for a mod's setting other than a key.
namespace FFXSettingHelp
{
    FText Of(const FFFXSettingDefinition& Definition);
}
