#pragma once

#include "Channels/FFXChannelHandles.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Levels/FFXRoomLevelDiscovery.h"
#include "FFXLevelDirectorSubsystem.generated.h"

class UFFXLevelSubsystem;
class UFFXRoomSubsystem;
class ULevelStreamingDynamic;

// Bot: The channel ffx.player, from the mod's PlayerModule.cs.
USTRUCT()
struct FFFXPlayerRecord
{
    GENERATED_BODY()

    UPROPERTY() bool bHeldByScript = false;
};

// Shows the UE5 levels that replace the level FFX shows, and keeps loaded, hidden, those of the level its room is played on, which
// a battle goes back to, and of the one it is about to load. Each FFX level streams the base level, then every level found for it
// by its FFX level name suffix, the project's and listed mods'; as each loads, before its actors begin play, the actors standing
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
    // Bot: FFX can finish a step, and so enter a room, just after UE5 pauses.
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;

    // Bot: Whether a field script holds the player: a scene, a talk or a chest. Never in battle.
    bool IsScriptTakeover() const;

private:
    struct FStreamedLevel
    {
        TWeakObjectPtr<ULevelStreamingDynamic> Streaming;
        FFXRoomLevelAsset Asset;
        TSet<FName> Leaving;
        bool bSettled = false;
    };

    // Bot: The UE5 levels streamed in for one of FFX's.
    struct FResidentLevel
    {
        FString Name;
        TArray<FStreamedLevel> Levels;

        void SetVisible(bool bVisible) const;
        void Unload();
        void SettleLoadedLevels();
    };

    UPROPERTY(Transient)
    TObjectPtr<UFFXLevelSubsystem> FfxLevel;
    UPROPERTY(Transient)
    TObjectPtr<UFFXRoomSubsystem> Room;
    TFFXStateReceiver<FFFXPlayerRecord> Player;

    TArray<FString> WantedNames;
    TArray<FResidentLevel> Residents;

    void Stream(const FString& Name);
    static TArray<FFXRoomLevelAsset> ResolveLevels(const FString& Name);
    ULevelStreamingDynamic* StreamLevel(const FString& PackageName);
    UFUNCTION()
    void SettleLoadedLevels();
};
