#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class FFFXBattleEffectRuleIndex;
class SWidget;

// Bot: An FFX Effects row's stand-in picker: FFX's effect (no rule listing the row's keys), hide only, or a checklist of Niagara
// systems and actor Blueprints under /Game, as an actor's Replaced By: every one ticked spawns.
namespace FFXStandInMenu
{
    // Bot: Edits the rules listing RuleKeys, a new one named Name.
    TSharedRef<SWidget> Make(TArray<int32> RuleKeys, FString Name, TSharedRef<FFFXBattleEffectRuleIndex> Rules);
}

#endif
