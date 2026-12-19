#pragma once

#include "CoreMinimal.h"
#include "StandIns/FFXStandInClaims.h"

struct FAssetData;

// Bot: What an actor Blueprint stands in for, as its asset registry tag holds it: written when the Blueprint is saved,
// so FFXBridge finds every stand-in without loading one.
struct FFXBRIDGE_API FFXStandInSummary
{
    static const FName Tag;

    FFFXStandInClaims Claims;

    // Bot: Nothing to show but its root and its stand-in parts: it only claims, and never spawns.
    bool bClaimsOnly = false;

    bool operator==(const FFXStandInSummary& Other) const { return bClaimsOnly == Other.bClaimsOnly && Claims == Other.Claims; }

    // Bot: Its defaults' claims, the actor's and its components' together; unset when none of them is a stand-in.
    static TOptional<FFXStandInSummary> Of(const UClass& ActorClass);

    FString Write() const;
    static TOptional<FFXStandInSummary> Read(const FAssetData& Asset);

#if WITH_EDITOR
    static void Register();
    static void Unregister();
#endif
};
