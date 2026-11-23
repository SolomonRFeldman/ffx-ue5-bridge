#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXSceneIdentity.h"
#include "FFXLevelDirectorSubsystem.generated.h"

class ULevelStreamingDynamic;

// Directs mapping of FFX levels to UE5 levels. Creates levels dynamically using a template.
// Keys levels based on ffx level name suffix. Every level found for a room, the project's and listed mods', streams in;
// as each loads, before its actors begin play, the actors standing in for replacements a higher mod kept leave (FFXRoomRoles).
UCLASS()
class FFXBRIDGE_API UFFXLevelDirectorSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;

private:
    struct FSceneKey
    {
        FString LevelName;
        FString DisplayName;
        FString AreaCode;
        FString Folder;

        bool IsBattle() const { return LevelName.StartsWith(TEXT("btlmap/")); }
        FString ToString() const;
    };

    struct FStreamedLevel
    {
        TWeakObjectPtr<ULevelStreamingDynamic> Streaming;
        FFXRoomLevelAsset Asset;
        TSet<FName> Leaving;
        bool bSettled = false;
    };

    // The levels streamed in for one FFX room.
    struct FResidentRoom
    {
        FString LevelName;
        TArray<FStreamedLevel> Levels;

        bool IsEmpty() const { return Levels.IsEmpty(); }
        void SetVisible(bool bVisible) const;
        void Unload();
        void SettleLoadedLevels();
    };

    FFXSceneIdentityReader IdentityReader;

    FString ActiveLevelName;

    TSet<FString> CreationFailed;

    FResidentRoom ResidentField;
    FResidentRoom ResidentBattle;

    bool ApplyKey(const FSceneKey& Key, const TArray<FFXRoomLevelAsset>& Levels);
    bool StreamRoom(FResidentRoom& Room, const FSceneKey& Key, const TArray<FFXRoomLevelAsset>& Levels);
    TArray<FFXRoomLevelAsset> ResolveLevels(const FSceneKey& Key);
#if WITH_EDITOR
    FString CreateLevelFromTemplate(const FSceneKey& Key);
#endif
    ULevelStreamingDynamic* StreamLevel(const FString& PackageName);
    UFUNCTION()
    void SettleLoadedLevels();
    static FString AreaDisplayName(const FString& AreaCode);
    static FString LevelAssetName(const FSceneKey& Key);
    static FString LevelNameSuffix(const FSceneKey& Key);
    static FString SanitiseForAssetName(const FString& Text);
};
