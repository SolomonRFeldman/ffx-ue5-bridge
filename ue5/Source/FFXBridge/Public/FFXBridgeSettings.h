#pragma once

#include "CoreMinimal.h"
#include "CharacterAnimation/SkeletonProfiles/FFXSkeletonProfile.h"
#include "Engine/DeveloperSettings.h"
#include "Templates/SubclassOf.h"
#include "FFXBridgeSettings.generated.h"

USTRUCT()
struct FFFXLibraryMount
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Mounted FFX Actors")
    FString Model;

    UPROPERTY(EditAnywhere, NoClear, Category = "Mounted FFX Actors")
    TSubclassOf<UFFXSkeletonProfile> Profile;

    UPROPERTY(EditAnywhere, Category = "Mounted FFX Actors")
    bool bMounted = false;
};

// Editor preferences for the FFX Bridge plugin.
UCLASS(config = EditorPerProjectUserSettings, meta = (DisplayName = "FFX Bridge"))
class FFXBRIDGE_API UFFXBridgeSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UFFXBridgeSettings();

    // Bot: Fahrenheit's folder, the one with bin and mods in it. Left empty, it's the one install-fahrenheit.ps1 put in this repo. FFX is the one its launcher's Path to Game names.
    UPROPERTY(config, EditAnywhere, Category = "FFX")
    FDirectoryPath FahrenheitDirectory;

    // Bot: Start FFX in the background as the editor starts, unless one already runs, as the packaged game always does. Restart the editor after changing it.
    UPROPERTY(config, EditAnywhere, Category = "FFX", meta = (DisplayName = "Launch FFX"))
    bool bLaunchFFXInEditor = true;

    UPROPERTY(config, EditAnywhere, Category = "Mounted FFX Actors")
    TArray<FFFXLibraryMount> LibraryMounts;

    // Bot: Run in each play-in-editor session's viewport as it starts.
    UPROPERTY(config, EditAnywhere, Category = "Play Sessions")
    TArray<FString> PlaySessionConsoleCommands;

    // Bot: Where the mod writes skeleton and motion dumps.
    FString ExtractDirectory() const;

    virtual FName GetContainerName() const override { return TEXT("Editor"); }
    virtual FName GetCategoryName() const override { return TEXT("Plugins"); }
};
