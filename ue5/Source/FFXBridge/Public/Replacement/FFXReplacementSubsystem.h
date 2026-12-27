#pragma once

#include "Containers/Ticker.h"
#include "CoreMinimal.h"
#include "Subsystems/EngineSubsystem.h"
#include "Mods/FFXModLoadOrder.h"
#include "MotionReplacement/FFXMotionReplacements.h"
#include "Replacement/FFXEffectiveReplacements.h"
#include "StandIns/FFXStandInDiscovery.h"
#include "StandIns/FFXStandInPreloader.h"
#include "FFXReplacementSubsystem.generated.h"

struct FAssetData;
struct FFFXSuppression;

// Bot: Merges the stand-ins and motion sets of the project and listed mods, and the shapes their room levels' replacements claim, and
// says what of FFX's own they leave out: published on startup, when stand-ins, motion sets or room levels appear, go or are
// saved, and when a stand-in starts or stops claiming. One instance spans editor and PIE sessions.
UCLASS()
class FFXBRIDGE_API UFFXReplacementSubsystem : public UEngineSubsystem
{
    GENERATED_BODY()

public:
    static UFFXReplacementSubsystem& Get();

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    void Publish();

    // Turns a stand-in on or off until play ends, from the next frame. While it is off, what it claims goes to the next mod
    // that claims it, or back to FFX's own. Everything standing in for an FFX actor whose claims changed spawns afresh,
    // additions included. To decide it wherever its creature appears, call it from a second stand-in that Adds to that model.
    UFUNCTION(BlueprintCallable, Category = "FFX|Stand-Ins")
    void SetStandInClaiming(TSubclassOf<AActor> StandIn, bool bClaiming);

    UFUNCTION(BlueprintPure, Category = "FFX|Stand-Ins")
    bool IsStandInClaiming(TSubclassOf<AActor> StandIn) const;

    // Bot: Bumped on every Publish and change of what claims, so readers can tell what plays changed.
    uint32 GetRevision() const { return Revision; }

    // Bot: Every stand-in merged by load order, of those claiming. What plays.
    const TArray<FFFXActorStandIn>& GetActorReplacements() const { return Effective.ActorReplacements; }
    const TArray<FFFXActorStandIn>& GetActorAdditions() const { return Effective.ActorAdditions; }
    const TFFXEffectRules<FFFXFieldEffectEntry>& GetFieldEffectRules() const { return Effective.FieldEffectRules; }
    const TFFXEffectRules<int32>& GetSpellRules() const { return Effective.SpellRules; }
    const TFFXEffectRules<int32>& GetBattleEffectRules() const { return Effective.BattleEffectRules; }

    // Bot: Whether FFX's own actor of the model shows lit by UE5 in the room FFX calls Room.
    bool IsRealizedInRoom(const FString& Room, const FString& Model) const { return Effective.IsRealizedInRoom(Room, Model); }

    // Bot: The models realized for the room that show now, so FFX's own stop drawing in UE5. No change of what plays.
    void SetShownRealizedModels(const TSet<FString>& Models);

    // Bot: What of FFX's own UE5 leaves out now, and word that it changed. UFFXSuppressionSubsystem tells FFX.
    FFFXSuppression GetSuppression() const;
    FSimpleMulticastDelegate OnSuppressionChanged;

    const FFXMotionReplacements& GetMotionReplacements() const { return MotionReplacements; }

    // Bot: Reports once, as an error, a loaded stand-in class whose defaults no longer claim what its saved summary
    // says: what plays is the summary, so the Blueprint needs saving.
    void CheckLoadedStandIn(const UClass& Loaded);

#if WITH_EDITOR
    // Bot: The mount root the editor's catalogs show and edit (FFXModLoadOrder::Roots).
    const FString& GetAuthoringRoot() const { return AuthoringRoot; }
    void SetAuthoringRoot(const FString& Root);
    bool IsInAuthoringRoot(const FSoftObjectPath& Path) const;

    // Bot: Bumped on every Publish and authoring root change, so the catalogs can tell what they show changed.
    uint32 GetAuthoringRevision() const { return AuthoringRevision; }

    // Bot: The authoring root's own stand-ins and their effect rules (RuleIndex is the index in
    // GetAuthoringStandIns): what the editor's catalogs show and edit.
    const TArray<FFXStandInAsset>& GetAuthoringStandIns() const { return AuthoringStandIns; }
    const TFFXEffectRules<FFFXFieldEffectEntry>& GetAuthoringFieldEffectRules() const { return AuthoringFieldEffectRules; }
    const TFFXEffectRules<int32>& GetAuthoringSpellRules() const { return AuthoringSpellRules; }
    const TFFXEffectRules<int32>& GetAuthoringBattleEffectRules() const { return AuthoringBattleEffectRules; }
#endif

private:
    void PublishIfReplacementSource(const FAssetData& Asset);
    void ForgetClaiming();
    void PublishClaimingNextFrame();

    // Bot: Merges the stand-ins claiming now.
    void PublishClaiming();
    bool IsStandIn(const UClass* Class) const;
    bool IsClaiming(const FSoftObjectPath& StandIn, const FFXStandInSummary& Summary) const;

    FFXStandInPreloader StandInPreloader;
    FFXMotionReplacements MotionReplacements;
    uint32 Revision = 0;
    FFXEffectiveReplacements Effective;
    TSet<FString> ShownRealizedModels;
    TMap<FSoftObjectPath, FFXStandInSummary> PublishedSummaries;
    TSet<FSoftObjectPath> CheckedStandIns;
    TArray<FFXStandInAsset> StandIns;
    TArray<FFXRoomLevelAsset> RoomLevels;
    // Bot: The stand-ins Set Stand In Claiming was called for; the rest claim as they were saved to at the start.
    TMap<FSoftObjectPath, bool> ClaimingSet;
    FTSTicker::FDelegateHandle PendingPublish;

#if WITH_EDITOR
    void GatherAuthoring();

    FString AuthoringRoot = FFXModLoadOrder::ProjectRoot;
    uint32 AuthoringRevision = 0;
    TArray<FFXStandInAsset> AuthoringStandIns;
    TFFXEffectRules<FFFXFieldEffectEntry> AuthoringFieldEffectRules;
    TFFXEffectRules<int32> AuthoringSpellRules;
    TFFXEffectRules<int32> AuthoringBattleEffectRules;
#endif
};
