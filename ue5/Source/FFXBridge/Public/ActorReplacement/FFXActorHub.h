#pragma once

#include "CoreMinimal.h"
#include "ActorReplacement/FFXActorTypes.h"
#include "ActorReplacement/FFXCharacterSource.h"
#include "CharacterAnimation/SkeletonProfiles/FFXReferenceStance.h"
#include "CharacterAnimation/Transport/FFXActorAnimationChannel.h"
#include "ActorReplacement/FFXActorPlacement.h"
#include "Channels/FFXChannelHandles.h"
#include "FFXBridgeLink.h"
#include "Replacement/FFXEffectiveReplacements.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/SoftObjectPtr.h"
#include "FFXActorHub.generated.h"

class FFFXActorClipFeed;
class FFFXActorMotionCache;
class FFFXActorPoseSource;
class FFFXMotionClipLibrary;
class UFFXSkeletonProfile;
struct FFFXActorClipPose;

// Reads FFX's actor state in a play world at the start of each frame that selects a new FFX update, before any actor
// ticks, and holds it until the next one. Spawns the stand-ins claiming each FFX actor's model on it, replacements and
// additions, or else, in a room whose actors are realized, FFX's own model lit by UE5 (AFFXRealizedActor), which counts
// as FFX's own in every query; and answers queries by handle. An occupancy's end retires them (FFXStandInRetirement). A spawned actor that destroys
// itself isn't respawned.
UCLASS()
class FFXBRIDGE_API UFFXActorHub : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldEndPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    // Bot: Broadcast each frame before any actor ticks, with whether the hub has just read a new FFX update.
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnFrameStart, bool);
    FOnFrameStart OnFrameStart;

    // Bot: The FFX actor the hub spawned Actor for; unset for anything it did not spawn.
    FFFXActorHandle GetBoundActor(const AActor* Actor) const;

    // Bot: Every FFX actor currently of Model, e.g. "chr/pc/c001", replaced or not.
    TArray<FFFXActorHandle> GetActorsWithModel(const FString& Model);

    // Bot: The FFX actor in Slot of FFX's actor array; unset for a slot out of range or with no model.
    FFFXActorHandle GetActorInSlot(int32 Slot) const { return OccupantHandle(Slot); }

    TArray<FFFXActorHandle> GetActors() const;

    // Bot: Whether an actor the hub spawned replaces the FFX actor in Slot of FFX's actor array.
    bool IsReplaced(int32 Slot) const;

    // Bot: Whether a stand-in claims the FFX actor's model to replace it, so FFX's own isn't shown: also one with nothing
    // to show, or whose class fails to load, which spawn no replacing actor.
    bool IsModelReplaced(const FFFXActorHandle& FfxActor) const { return FfxActor.IsSet() && ReplacedModels.Contains(FfxActor.ModelId); }

    // Bot: The actors the hub spawned to replace the FFX actor; empty when FFX's own shows, or when a stand-in with
    // nothing to show replaces it (IsModelReplaced).
    TArray<AActor*> GetReplacingActors(const FFFXActorHandle& FfxActor) const;
    // Bot: The same, for the FFX actor in an actor array slot; none for an empty slot.
    TArray<AActor*> GetReplacingActorsInSlot(int32 Slot) const { return GetReplacingActors(OccupantHandle(Slot)); }

    // Bot: Every actor the hub has spawned on an FFX actor, replacements and additions.
    TArray<AActor*> GetStandIns() const;

    // Bot: FFX's game tick, once per 30 Hz update.
    int64 GetTick() const;

    // Bot: The placement in the frame the bridge camera shows; false once the FFX actor is gone.
    bool TryGetPlacement(const FFFXActorHandle& FfxActor, FFFXActorPlacementState& Placement) const;

    // Bot: The FFX actors FFX attaches to one of Holder's model points (a weapon in its hand) in that frame.
    TArray<FFFXActorHandle> GetAttachedActors(const FFFXActorHandle& Holder) const;

    // Bot: The clip FFX shows on the actor and the frame of it, in the update the bridge camera shows.
    bool TryGetClip(const FFFXActorHandle& FfxActor, FFFXActorClipRecord& Clip) const;

    // Bot: The actor's babble in that update; false once the FFX actor is gone.
    bool TryGetBabble(const FFFXActorHandle& FfxActor, FFFXActorBabble& Babble) const;

    // Bot: The model's FFX motion, no skeleton profile involved: its joints and every clip it plays,
    // for an FFFXActorClipPlayer fed TryGetClip and GetTick each tick. Built once per model and
    // shared until FFX releases it; null, logged once, for a model with no mirrored skeleton.
    TSharedPtr<FFFXMotionClipLibrary> GetMotionLibrary(uint16 ModelId);

    // Bot: GetMotionLibrary's motion on a skeleton profile's skeleton, conformed to Reference when it is set, built once per
    // model, profile and reference;
    // null, logged once, for a model with none or one the profile does not serve.
    TSharedPtr<const FFFXCharacterSource> GetCharacterSource(uint16 ModelId, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference = {});

    // Bot: A new pose source on the FFX actor's clips, on Profile's skeleton, for one consumer such as an anim
    // instance or node. Every source on one actor shares its clip player. Game thread. Null, logged once, for
    // a gone actor or a model the profile does not serve.
    TSharedPtr<FFFXActorPoseSource> MakePoseSource(const FFFXActorHandle& FfxActor, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference = {});

    // Bot: The FFX actor's clip pose this frame, the one its pose sources give: a component-space transform per FFX
    // joint, Unreal basis. Before FFX starts a clip, the held rest pose FFX draws it in. False for a gone actor.
    bool SampleJointPose(const FFFXActorHandle& FfxActor, TArray<FTransform>& OutComponentPose);

    // Bot: Where to sample that pose, for a reader that samples it on another thread. Game thread; false for a gone actor.
    bool TryGetClipPose(const FFFXActorHandle& FfxActor, FFFXActorClipPose& OutPose);

    // Bot: Component-to-world for a root whose space is FFXModelBasis, from FFX's render matrix.
    static FTransform ToUnreal(const FMatrix& RenderMatrix);

private:
    struct FModelStandIn
    {
        TSoftClassPtr<AActor> Class;
        bool bReplaces = true;

        bool operator==(const FModelStandIn& Other) const { return Class == Other.Class && bReplaces == Other.bReplaces; }
    };

    struct FSlotOccupant
    {
        int32  ModelId = INDEX_NONE;
        uint32 Generation = 0;
        TArray<FModelStandIn> StandIns;
        TArray<TWeakObjectPtr<AActor>> Spawned;
        TArray<TWeakObjectPtr<AActor>> Replacing;
        TSharedPtr<FFFXActorClipFeed> ClipFeed;
    };

    void OnWorldPreActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);
    bool ReadFrame();
    bool IsActorValid(const FFFXActorHandle& FfxActor) const;
    bool EnsureChannels();
    // Bot: Maps the channels' new generations. After a game restart every FFX actor is new, so every occupancy ends.
    void FollowChannels();
    // Bot: False, logged once, until the actor channels are open.
    bool HasMotion(uint16 ModelId);
    bool ReadPlacements();
    void UpdateOccupant(int32 Slot, int32 ModelId, const FFFXActorPlacement& Placement);
    void EndOccupancy(int32 Slot);
    // Bot: Rebuilds StandInsByModel when the stand-ins have changed, reporting bad model paths once.
    void RefreshReplacementIndex();
    void IndexStandIns(const TArray<FFFXActorStandIn>& StandIns, bool bReplaces);
    // Bot: The room's own name, kept while FFX names none between two rooms.
    void FollowRoom();
    TArray<FModelStandIn> StandInsOf(int32 ModelId) const;
    // Bot: Ends the slots whose model's stand-ins changed, so their next update spawns the new ones.
    void EndOccupanciesOfChangedModels();
    // Bot: Hands on the realized models that show, whose FFX actors can stop drawing.
    void PublishShownRealizedModels() const;
    void SpawnReplacements(int32 Slot, const FFFXActorPlacement& Placement);
    FFFXActorHandle HandleFor(int32 Slot) const;
    FFFXActorClipFeed& EnsureClipFeed(const FFFXActorHandle& FfxActor, TSharedRef<FFFXMotionClipLibrary> Library);
    // Bot: Unset for a slot out of range or with no model.
    FFFXActorHandle OccupantHandle(int32 Slot) const;
    bool ResolveModel(const FString& Model, uint16& OutModelId);
    void Fail(const FString& Reason);

    FFXActorAnimationChannel AnimationChannel;
    TFFXStateReceiver<FFFXActorPlacements> Placements;
    TSharedPtr<FFFXActorMotionCache> Motion;
    bool bChannelsOpen = false;
    bool bChannelsFailed = false;

    FDelegateHandle PreActorTickHandle;
    FFXBridgeLink Bridge;

    uint32 IndexedRevision = 0;
    FString Room;
    TMap<uint16, TArray<FModelStandIn>> StandInsByModel;
    TSet<uint16> ReplacedModels;

    // Bot: One per slot of FFX's actor array, which FFX reallocates on each event jump.
    TArray<FSlotOccupant> Slots;
    // Bot: FFX's actors as of the last update the bridge selected.
    FFFXActorPlacements FramePlacements;
    TArray<FFFXActorClipRecord> FrameClips;
    uint32 PlacementFrameId = 0;
    int64 FrameTick = 0;
    uint32 LastGeneration = 0;
    TMap<TWeakObjectPtr<const AActor>, FFFXActorHandle> Bindings;

    TSet<FString> ReportedFailures;
};
