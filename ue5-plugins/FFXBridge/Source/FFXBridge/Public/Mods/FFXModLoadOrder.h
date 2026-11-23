#pragma once

#include "CoreMinimal.h"

// The player's mod priority, read from Mods/loadorder: one mod (plugin) name per line, later lines
// overriding earlier ones, as Fahrenheit's own loadorder does. The project's own content ranks below every mod.
class FFXBRIDGE_API FFXModLoadOrder
{
public:
    static constexpr int32 ProjectPriority = 0;

    // Bot: The project's mount root, as a mod's is its name.
    static constexpr const TCHAR* ProjectRoot = TEXT("Game");

    static FFXModLoadOrder Read();

    static FString FilePath();

    // Unset for a mod the player has not listed.
    TOptional<int32> PriorityOfPackage(const FString& PackageName) const;

    static FString MountRootOf(const FString& PackageName);
    static FString MountRootOf(const FSoftObjectPath& Path);
    static bool IsInRoot(const FSoftObjectPath& Path, const FString& Root);

private:
    TArray<FString> Mods;
};
