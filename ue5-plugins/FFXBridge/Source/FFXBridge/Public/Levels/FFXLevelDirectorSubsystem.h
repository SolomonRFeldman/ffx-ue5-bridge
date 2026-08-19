#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Levels/FFXSceneIdentity.h"
#include "FFXLevelDirectorSubsystem.generated.h"

class ULevelStreamingDynamic;

// Directs mapping of FFX levels to UE5 levels. Creates levels dynamically using a template.
// Keys levels based on ffx level name suffix.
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

    FFXSceneIdentityReader IdentityReader;

    FString ActiveLevelName;

    TSet<FString> CreationFailed;

    FString ResidentFieldLevelName;
    TWeakObjectPtr<ULevelStreamingDynamic> ResidentFieldLevel;
    FString ResidentBattleLevelName;
    TWeakObjectPtr<ULevelStreamingDynamic> ResidentBattleLevel;

    bool ApplyKey(const FSceneKey& Key, const FString& PackageName);
    FString ResolveLevelPackage(const FSceneKey& Key);
    FString FindExistingLevelPackage(const FSceneKey& Key) const;
#if WITH_EDITOR
    FString CreateLevelFromTemplate(const FSceneKey& Key);
#endif
    ULevelStreamingDynamic* StreamLevel(const FString& PackageName);

    static void SetLevelVisible(ULevelStreamingDynamic* Level, bool bVisible);
    static void UnloadLevel(ULevelStreamingDynamic* Level);
    static FString AreaDisplayName(const FString& AreaCode);
    static FString LevelAssetName(const FSceneKey& Key);
    static FString LevelNameSuffix(const FSceneKey& Key);
    static FString SanitiseForAssetName(const FString& Text);
};
