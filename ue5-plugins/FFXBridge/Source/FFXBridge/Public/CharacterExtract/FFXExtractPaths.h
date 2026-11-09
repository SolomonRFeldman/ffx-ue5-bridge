#pragma once

#include "CoreMinimal.h"
#include "FFXBridgeSettings.h"
#include "Misc/Paths.h"

// Bot: Where the mod's dev dump (DevDumpModule) writes.
namespace FFXExtractPaths
{
    inline FString Directory()
    {
        return GetDefault<UFFXBridgeSettings>()->ExtractDirectory();
    }

    inline FString Skeletons()
    {
        return FPaths::Combine(Directory(), TEXT("skeletons"));
    }

    // Bot: ModelPath is e.g. chr/mon/m001, written as chr_mon_m001.fxsk.
    inline FString Skeleton(const FString& ModelPath)
    {
        return FPaths::Combine(Skeletons(), ModelPath.Replace(TEXT("/"), TEXT("_")) + TEXT(".fxsk"));
    }

    inline FString ModelPathOfSkeleton(const FString& SkeletonFile)
    {
        return FPaths::GetBaseFilename(SkeletonFile).Replace(TEXT("_"), TEXT("/"));
    }

    // Bot: The battle effect catalog Dump FFX writes (BattleEffectCatalogWriter.cs).
    inline FString BattleEffectCatalog()
    {
        return FPaths::Combine(Directory(), TEXT("effects"), TEXT("battle_effects.json"));
    }

    inline FString Motion()
    {
        return FPaths::Combine(Directory(), TEXT("motion"));
    }

    // Bot: "0x{global motion id:X8}\t{name}" per line, written by Dump FFX with the clips.
    inline FString MotionNames()
    {
        return FPaths::Combine(Motion(), TEXT("motion_names.tsv"));
    }
}
