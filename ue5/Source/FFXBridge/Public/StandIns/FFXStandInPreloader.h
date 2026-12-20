#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"

// Bot: Keeps the classes the effect rules spawn in memory, with the Niagara systems, materials and textures
// they hold. They load in the background when the rules are published, so an FFX effect finds its stand-in already
// loaded instead of loading it on the frame the effect starts. In the editor their Niagara systems compile then too.
class FFXBRIDGE_API FFXStandInPreloader
{
public:
    // Bot: Requests Classes before letting go of the previous set, so a class in both stays loaded.
    void Preload(const TArray<FSoftObjectPath>& Classes);

private:
    FStreamableManager Streamable;
    TSharedPtr<FStreamableHandle> Loaded;
};
