#pragma once

#include "CoreMinimal.h"
#include "StandIns/FFXStandInSummary.h"
#include "UObject/SoftObjectPtr.h"

class AActor;
struct FAssetData;

// Bot: One stand-in Blueprint as the asset registry lists it, ranked by the load order.
struct FFXStandInAsset
{
    TSoftClassPtr<AActor> Class;
    FString Name;
    int32 Priority = 0;
    FFXStandInSummary Summary;

    // Bot: What spawns for it: nothing for one that only claims.
    TSoftClassPtr<AActor> Spawned() const { return Summary.bClaimsOnly ? TSoftClassPtr<AActor>() : Class; }
};

// Finds every stand-in Blueprint of the project and the listed mods, highest priority first. A mod the player has not
// listed contributes nothing and is reported once.
class FFXStandInDiscovery
{
public:
    TArray<FFXStandInAsset> Gather();

    // Bot: The class a Blueprint's registry entry says it generates; invalid for one that has none.
    static FSoftObjectPath GeneratedClassOf(const FAssetData& Blueprint);

private:
    TSet<FString> ReportedUnlisted;
};
