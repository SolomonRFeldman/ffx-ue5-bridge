#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "Levels/FFXSceneIdentity.h"
#include "FFXLevelDirectorSubsystem.generated.h"

class ULevelStreamingDynamic;

// Directs mapping of FFX levels to UE5 levels. Every room streams the base level, then every level found for it by its
// FFX level name suffix, the project's and listed mods'; as each loads, before its actors begin play, the actors standing
// in for replacements a higher mod kept leave (FFXRoomRoles). The base ranks below the project's levels and every mod's.
UCLASS()
class FFXBRIDGE_API UFFXLevelDirectorSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override { return Super::IsTickable() && GetWorld()->HasBegunPlay(); }
    virtual TStatId GetStatId() const override;

    // FFX's own name for the room it is in now, e.g. "map/bsil/bsil05" or, in battle, "btlmap/bsil/bsil05_a"; empty while
    // no FFX runs. Known before the room's UE5 levels load.
    UFUNCTION(BlueprintPure, Category = "FFX|Levels")
    FString GetRoomName() const;

    // Bot: Whether a field script holds the player: a scene, a talk or a chest. Never in battle.
    bool IsScriptTakeover() const { return bScriptTakeover; }

private:
    struct FSceneKey
    {
        FString LevelName;
        FString DisplayName;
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

    // Bot: The levels streamed in for one FFX room.
    struct FResidentRoom
    {
        FString LevelName;
        TArray<FStreamedLevel> Levels;

        bool IsEmpty() const { return Levels.IsEmpty(); }
        void SetVisible(bool bVisible) const;
        void Unload();
        void SettleLoadedLevels();
    };

    TFFXStateReceiver<FFFXSceneIdentity> Scene;
    FString ActiveLevelName;
    bool bScriptTakeover = false;

    FResidentRoom ResidentField;
    FResidentRoom ResidentBattle;

    bool ApplyKey(const FSceneKey& Key, const TArray<FFXRoomLevelAsset>& Levels);
    bool StreamRoom(FResidentRoom& Room, const FSceneKey& Key, const TArray<FFXRoomLevelAsset>& Levels);
    static TArray<FFXRoomLevelAsset> ResolveLevels(const FSceneKey& Key);
    ULevelStreamingDynamic* StreamLevel(const FString& PackageName);
    UFUNCTION()
    void SettleLoadedLevels();
};
