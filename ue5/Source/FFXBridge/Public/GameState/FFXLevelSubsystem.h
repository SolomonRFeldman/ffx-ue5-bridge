#pragma once

#include "CoreMinimal.h"
#include "GameState/FFXGameStateSubsystem.h"
#include "GameState/FFXLevelTypes.h"
#include "Levels/FFXRoomReplacementComponent.h"
#include "StandIns/FFXStandInClaims.h"
#include "Templates/PimplPtr.h"
#include "FFXLevelSubsystem.generated.h"

class FFFXLevelEffects;
class FFFXLevelViews;
class UFFXActor;
class UFFXActorSubsystem;
class UFFXEffectRegistry;
class UFFXLevelEffect;
class UFFXSessionSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXLevelEvent, const FString&, LevelName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXLightingChanged, const FFFXLevelLighting&, Lighting);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFFXWindChanged, const FFFXWindState&, Wind);

// The level FFX shows: its ground, lighting, wind and effects, and what of it UE5 replaces. Each room is played on one, and a battle often
// brings its own, until it ends. A UE5 level replaces it when its name ends in FFX's, as "MyMod_bsil05" does for "map/bsil/bsil05".
UCLASS(MinimalAPI)
class UFFXLevelSubsystem : public UFFXGameStateSubsystem
{
    GENERATED_BODY()

public:
    FFXBRIDGE_API virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);
    virtual void RaiseEvents() override;
    virtual FString Describe() const override;

    // FFX's own name for the level, e.g. "map/bsil/bsil05", or a battle's own, "btlmap/bsil/bsil05_a".
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API const FString& GetLevelName() const;

    // All the ground FFX's characters stand on. In most battles' own levels it is one flat sheet; where there is none, as on the
    // title screens, it has no triangles.
    UFUNCTION(BlueprintCallable, Category = "FFX|Level", meta = (DisplayName = "Get Ground"))
    FFXBRIDGE_API const FFFXLevelGround& GetGround() const;

    // The ground straight below a location: where it is, how lit FFX finds a character there and whether the player may walk
    // there. False where there is none.
    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Ground At"))
    FFXBRIDGE_API bool TryGetGroundAt(const FVector& Location, FFFXGroundPoint& Ground) const;

    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Lighting"))
    FFXBRIDGE_API const FFFXLevelLighting& GetLighting() const;

    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Wind"))
    FFXBRIDGE_API const FFFXWindState& GetWind() const;

    // Whether a UE5 level replaces this part of it. The lighting every level starts with is FFX's own, so it doesn't count.
    UFUNCTION(BlueprintPure, Category = "FFX|Level")
    FFXBRIDGE_API bool IsPartReplaced(EFFXRoomPart Part) const;

    // The effects FFX placed in the level, such as fires, smoke and save spheres, by their entry number, also those that don't run.
    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Level Effects"))
    FFXBRIDGE_API TArray<UFFXLevelEffect*> GetEffects() const;

    // The effect a stand-in is there for. None for an actor that is no stand-in of one.
    UFUNCTION(BlueprintPure, Category = "FFX|Level", meta = (DisplayName = "Get Level Effect Of Stand-In", DefaultToSelf = "StandIn"))
    FFXBRIDGE_API UFFXLevelEffect* GetEffectOf(const AActor* StandIn) const;

    // FFX is about to load another level, for the next room or a battle. It doesn't fire for the few rooms whose script doesn't
    // tell, nor going back from a battle, and names the wrong level for a few scenes.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Level")
    FFFXLevelEvent OnLoading;

    // Another level is in, in FFX. The UE5 levels that replace it may still be loading.
    UPROPERTY(BlueprintAssignable, Category = "FFX|Level")
    FFFXLevelEvent OnLoaded;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Level")
    FFFXLightingChanged OnLightingChanged;

    UPROPERTY(BlueprintAssignable, Category = "FFX|Level")
    FFFXWindChanged OnWindChanged;

    // Bot: The bridge's: the level FFX is about to load, also as a save loads; empty when none is known.
    const FString& GetNextLevelName() const;

    // Bot: Each goes up whenever FFX sends another, also as a save loads, which no event tells of.
    uint32 GetLightingRevision() const;
    uint32 GetGroundRevision() const;

    // Bot: An effect's own, for what it answers.
    bool IsEffectReplaced(const UFFXLevelEffect& Effect) const;
    TArray<AActor*> FindEffectStandIns(const UFFXLevelEffect& Effect, TOptional<EFFXStandInRole> Role) const;
    UFFXActor* GetActorInSlot(int32 Slot) const;

private:
    // Bot: What the events have told of.
    struct FTold
    {
        FString Name;
        FString NextName;
        uint32 GamesStarted = 0;
        uint32 LightingRevision = 0;
        uint32 WindRevision = 0;
    };

    const TSet<EFFXRoomPart>& GetReplacedParts() const;

    TPimplPtr<FFFXLevelViews> Views;
    TPimplPtr<FFFXLevelEffects> Effects;
    UPROPERTY(Transient)
    TObjectPtr<UFFXActorSubsystem> Actors;
    UPROPERTY(Transient)
    TObjectPtr<UFFXEffectRegistry> EffectRegistry;
    UPROPERTY(Transient)
    TObjectPtr<UFFXSessionSubsystem> Session;
    FTold Told;
    // Bot: Worked out for one level when first asked, as finding its UE5 levels takes a search.
    mutable FString ReplacedPartsLevel;
    mutable TSet<EFFXRoomPart> ReplacedParts;
};
