#pragma once

#include "CoreMinimal.h"

// Bot: The player's mod priority, read from Mods/loadorder: one mod (plugin) name per line, later lines
// overriding earlier ones, as Fahrenheit's own loadorder does. The project's own content ranks below every mod.
class FFXBRIDGE_API FFXModLoadOrder
{
public:
    static constexpr int32 ProjectPriority = 0;

    // Bot: The project's mount root, as a mod's is its name.
    static constexpr const TCHAR* ProjectRoot = TEXT("Game");

    static FFXModLoadOrder Read();

    // Bot: Rewrites Mods/loadorder with these mods, lowest priority first.
    static bool Write(const TArray<FString>& Mods);

    static FString FilePath();

    // Bot: Lowest priority first.
    const TArray<FString>& GetMods() const { return Mods; }

    // Bot: ProjectRoot, then each mod, lowest priority first.
    TArray<FString> Roots() const;

    // Bot: Unset for a mod the player has not listed.
    TOptional<int32> PriorityOfMod(const FString& Mod) const;
    TOptional<int32> PriorityOfPackage(const FString& PackageName) const;

    // Bot: Warns, once per mod and kind, that an unlisted mod's content is ignored. Kind reads as "stand-ins".
    static void ReportUnlisted(const FString& PackageName, const FString& Kind);

    static FString MountRootOf(const FString& PackageName);
    static FString MountRootOf(const FSoftObjectPath& Path);
    static bool IsInRoot(const FSoftObjectPath& Path, const FString& Root);

    // Bot: "Project" for ProjectRoot, else the mod's name.
    static FString LabelOf(const FString& Root);

private:
    TArray<FString> Mods;
};
