#pragma once

#include "CoreMinimal.h"
#include "Replacement/FFXReplacementKeys.h"
#include "FFXStandInClaims.generated.h"

UENUM(BlueprintType)
enum class EFFXStandInRole : uint8
{
    // FFX's own stops showing, and the highest mod in the load order claiming it decides what shows instead.
    Replaces,
    // Shows beside whatever does, FFX's own or a replacement, and every mod's additions stack.
    Adds,
};

// The FFX things a Blueprint stands in for, spawned by FFXBridge wherever FFX shows one of them.
USTRUCT(BlueprintType)
struct FFXBRIDGE_API FFFXStandInClaims
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    EFFXStandInRole Role = EFFXStandInRole::Replaces;

    // Whether it claims as play starts, until Set Stand In Claiming says otherwise.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    bool bClaimsAtStart = true;

    // Spawned on every FFX actor of these models (e.g. chr/pc/c001), in any room, bound to it for as long as it lives.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    TArray<FString> Models;

    // Spawned wherever FFX runs one of these field effects.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    TArray<FFFXFieldEffectEntry> FieldEffectEntries;

    // Spawned on each target of these spells, by magic id: the number in its magic_NNNN file, e.g. 82 for Fira.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    TArray<int32> SpellMagicIds;

    // Spawned on the character these battle effects are drawn on.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "FFX")
    TArray<FFFXBattleEffectRuleKey> BattleEffects;

    bool operator==(const FFFXStandInClaims& Other) const
    {
        return Role == Other.Role && bClaimsAtStart == Other.bClaimsAtStart && Models == Other.Models && FieldEffectEntries == Other.FieldEffectEntries
            && SpellMagicIds == Other.SpellMagicIds && BattleEffects == Other.BattleEffects;
    }
};
