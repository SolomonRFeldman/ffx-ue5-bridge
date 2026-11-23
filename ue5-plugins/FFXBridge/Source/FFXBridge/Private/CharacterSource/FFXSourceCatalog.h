#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "CharacterSource/FFXSourceNaming.h"
#include "GameFramework/Actor.h"
#include "Templates/SubclassOf.h"

class UFFXSkeletonProfile;

// Bot: One catalog row: a model the mod dumped a skeleton for, or one mounted without a dump.
struct FFFXCatalogEntry
{
    FFFXSourceModel Model;
    int32 Clips = 0;
    bool  bDumped = false;

    bool operator==(const FFFXCatalogEntry& Other) const
    {
        return Model.Path == Other.Model.Path && Clips == Other.Clips && bDumped == Other.bDumped;
    }
};

// Bot: What the FFX source library can mount: every model in the mod's extract folder, each on one
// skeleton profile, and the per-user mount list (UFFXBridgeSettings::LibraryMounts) the library builds from.
namespace FFXSourceCatalog
{
    // Bot: Sorted by path.
    TArray<FFFXCatalogEntry> Scan();

    // Bot: Every concrete skeleton profile, by name.
    TArray<TSubclassOf<UFFXSkeletonProfile>> Profiles();

    // Bot: Null when the model is not mounted.
    TSubclassOf<UFFXSkeletonProfile> MountedProfile(const FString& ModelPath);

    // Bot: The profile the model mounts on, mounted or not: the last one picked, else its default
    // (FFXSourceDefaultProfile).
    TSubclassOf<UFFXSkeletonProfile> ChosenProfile(const FString& ModelPath);
    int32 MountedCount();

    // Bot: These save the user settings and notify their listeners, so the library rebuilds at once.
    // Unmounting keeps the model's chosen profile; picking a profile does not mount the model.
    void SetMounted(const FString& ModelPath, bool bMounted);
    void SetProfile(const FString& ModelPath, TSubclassOf<UFFXSkeletonProfile> Profile);
}

// Bot: Each model's replacing stand-ins in the authoring root, and those of other roots that play, re-read when the
// stand-ins are republished.
class FFFXCatalogReplacements
{
public:
    // Bot: The authoring root's stand-ins listing the model, replacing or adding.
    struct FState
    {
        TArray<TSoftClassPtr<AActor>> ReplacedBy;
    };

    void Update();
    const FState* Find(const FString& ModelPath) const { return States.Find(ModelPath); }

    // Bot: The Blueprints of other roots that replace the model in game; empty when the authoring root's own do.
    TConstArrayView<TSoftClassPtr<AActor>> PlayingElsewhere(const FString& ModelPath) const;
    bool HasStandIns(const FString& ModelPath) const { return States.Contains(ModelPath); }
    int32 NumWithStandIns() const { return States.Num(); }

    // Bot: The stand-in revision States were read at; changes with every republish.
    uint32 GetRevision() const { return Revision.Get(0); }

    bool IsReplacedBy(const FString& ModelPath, const TSoftClassPtr<AActor>& ReplacedBy) const;

    // Bot: Whether any of the model's ReplacedBy paths contains Text, deleted Blueprints included.
    bool IsReplacedByMatching(const FString& ModelPath, const FString& Text) const;
    void SetReplacedBy(const FString& ModelPath, const TSoftClassPtr<AActor>& ReplacedBy, bool bReplacing);

private:
    TMap<FString, FState> States;
    TMap<FString, TArray<TSoftClassPtr<AActor>>> ElsewhereByModel;
    TOptional<uint32> Revision;
};

#endif
