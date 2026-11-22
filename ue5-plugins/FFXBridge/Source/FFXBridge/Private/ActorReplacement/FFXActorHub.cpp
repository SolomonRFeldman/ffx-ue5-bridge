#include "ActorReplacement/FFXActorHub.h"

#include "ActorReplacement/FFXActorClipFeed.h"
#include "ActorReplacement/FFXActorMotionCache.h"
#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Pose/FFXActorPoseSource.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FFXBridgeComponent.h"
#include "Replacement/FFXReplacementMap.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Replacement/FFXStandInRetirement.h"
#include "SceneCapture/FFXWorldTransform.h"
#include "UObject/UObjectIterator.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorHub)

namespace
{
    const TCHAR* HubMissingFrameReason = TEXT("FFX's placements for the shown frame are missing; FFX actors stay put until they return");
}

bool UFFXActorHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXActorHub::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    PreActorTickHandle = FWorldDelegates::OnWorldPreActorTick.AddUObject(this, &UFFXActorHub::OnWorldPreActorTick);
}

void UFFXActorHub::Deinitialize()
{
    FWorldDelegates::OnWorldPreActorTick.Remove(PreActorTickHandle);
    Super::Deinitialize();
}

void UFFXActorHub::OnWorldPreActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld()) return;

    ReadFrame();
    OnFrameRead.Broadcast();
}

void UFFXActorHub::ReadFrame()
{
    UFFXBridgeComponent* BridgeComponent = GetBridge();
    if (!BridgeComponent) return;

    const uint32 FrameId = BridgeComponent->GetFrameId();
    if (FrameId == 0 || FrameId == LastFrameId || !EnsureChannels()) return;

    RefreshReplacementIndex();
    Motion->ForgetUnloaded();
    FollowChannels();

    FFXActorPlacementChannel::FRecord Record;
    if (!PlacementChannel.FindFrame(FrameId, Record))
    {
        Fail(HubMissingFrameReason);
        return;
    }

    // Bot: Every slot is read before any changes, so a frame the writer laps mid-read changes nothing.
    FramePlacements.SetNum(Record.ActorCount);
    for (int32 Slot = 0; Slot < Record.ActorCount; ++Slot)
    {
        if (PlacementChannel.ReadSlot(Record, FrameId, Slot, FramePlacements[Slot]) == FFXActorPlacementChannel::EResult::FrameMissing)
        {
            Fail(HubMissingFrameReason);
            return;
        }
    }
    LastFrameId = FrameId;

    for (int32 Slot = Record.ActorCount; Slot < Slots.Num(); ++Slot) EndOccupancy(Slot);
    Slots.SetNum(Record.ActorCount);

    for (int32 Slot = 0; Slot < Record.ActorCount; ++Slot)
    {
        const FFFXActorPlacement& Placement = FramePlacements[Slot];
        UpdateOccupant(Slot, Placement.bEnabled ? Placement.ModelId : INDEX_NONE, Placement);
    }
}

void UFFXActorHub::FollowChannels()
{
    const bool bPlacementRestarted = PlacementChannel.Refresh() == FFXGenerationalSection::EChange::NewSession;
    const bool bAnimationRestarted = AnimationChannel.Refresh() == FFXGenerationalSection::EChange::NewSession;
    if (!bPlacementRestarted && !bAnimationRestarted) return;

    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot) EndOccupancy(Slot);
    Slots.Reset();
}

void UFFXActorHub::UpdateOccupant(int32 Slot, int32 ModelId, const FFFXActorPlacement& Placement)
{
    FSlotOccupant& Occupant = Slots[Slot];
    if (Occupant.ModelId == ModelId) return;

    EndOccupancy(Slot);
    Occupant.ModelId = ModelId;
    Occupant.Generation = ++LastGeneration;

    if (ModelId != INDEX_NONE) SpawnReplacements(Slot, Placement);
}

void UFFXActorHub::EndOccupancy(int32 Slot)
{
    for (const TWeakObjectPtr<AActor>& Spawned : Slots[Slot].Spawned)
    {
        if (AActor* Actor = Spawned.Get()) FFXStandInRetirement::Retire(*Actor);
    }
    Slots[Slot].Spawned.Reset();
    Slots[Slot].ClipFeed.Reset();

    for (auto It = Bindings.CreateIterator(); It; ++It)
    {
        if (It->Value.Slot == Slot) It.RemoveCurrent();
    }
}

void UFFXActorHub::RefreshReplacementIndex()
{
    UFFXReplacementSubsystem* Replacements = GEngine->GetEngineSubsystem<UFFXReplacementSubsystem>();
    if (Replacements->GetRevision() == IndexedRevision) return;

    IndexedRevision = Replacements->GetRevision();
    const TMap<uint16, TArray<TSoftClassPtr<AActor>>> Previous = MoveTemp(ReplacedByModel);
    ReplacedByModel.Reset();

    if (const UFFXReplacementMap* Map = Replacements->GetMap())
    {
        for (const FFFXActorReplacement& Replacement : Map->ActorReplacements)
        {
            uint16 ModelId = 0;
            if (!Replacement.bEnabled || !ResolveModel(Replacement.Model, ModelId)) continue;

            TArray<TSoftClassPtr<AActor>>& Classes = ReplacedByModel.FindOrAdd(ModelId);
            if (!Replacement.ReplacedBy.IsNull()) Classes.Add(Replacement.ReplacedBy);
        }
    }
    EndOccupanciesOfChangedModels(Previous);
}

void UFFXActorHub::EndOccupanciesOfChangedModels(const TMap<uint16, TArray<TSoftClassPtr<AActor>>>& Previous)
{
    const TArray<TSoftClassPtr<AActor>> None;
    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
    {
        const int32 ModelId = Slots[Slot].ModelId;
        if (ModelId == INDEX_NONE) continue;

        const TArray<TSoftClassPtr<AActor>>* Before = Previous.Find(static_cast<uint16>(ModelId));
        const TArray<TSoftClassPtr<AActor>>* After  = ReplacedByModel.Find(static_cast<uint16>(ModelId));
        if ((Before ? *Before : None) == (After ? *After : None)) continue;

        EndOccupancy(Slot);
        Slots[Slot].ModelId = INDEX_NONE;
    }
}

void UFFXActorHub::SpawnReplacements(int32 Slot, const FFFXActorPlacement& Placement)
{
    const TArray<TSoftClassPtr<AActor>>* Classes = ReplacedByModel.Find(static_cast<uint16>(Slots[Slot].ModelId));
    if (!Classes) return;

    const FTransform Initial = ToUnreal(Placement.RenderMatrix);

    for (const TSoftClassPtr<AActor>& ReplacedBy : *Classes)
    {
        UClass* ActorClass = ReplacedBy.LoadSynchronous();
        if (!ActorClass)
        {
            Fail(FString::Printf(TEXT("%s's Replaced By %s doesn't load"), *FFXModelPath::Describe(static_cast<uint16>(Slots[Slot].ModelId)), *ReplacedBy.ToString()));
            continue;
        }

        AActor* Actor = GetWorld()->SpawnActorDeferred<AActor>(ActorClass, Initial, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        Slots[Slot].Spawned.Add(Actor);
        Bindings.Add(Actor, HandleFor(Slot));

        Actor->FinishSpawning(Initial);
    }
}

FFFXActorHandle UFFXActorHub::HandleFor(int32 Slot) const
{
    FFFXActorHandle Handle;
    Handle.Slot       = Slot;
    Handle.Generation = Slots[Slot].Generation;
    Handle.ModelId    = static_cast<uint16>(Slots[Slot].ModelId);
    return Handle;
}

bool UFFXActorHub::ResolveModel(const FString& Model, uint16& OutModelId)
{
    if (FFXModelPath::ToModelId(Model, OutModelId)) return true;

    Fail(FString::Printf(TEXT("'%s' isn't an FFX model, e.g. chr/pc/c001"), *Model));
    return false;
}

FFFXActorHandle UFFXActorHub::GetBoundActor(const AActor* Actor) const
{
    const FFFXActorHandle* Handle = Bindings.Find(Actor);
    return Handle ? *Handle : FFFXActorHandle();
}

TArray<FFFXActorHandle> UFFXActorHub::GetActorsWithModel(const FString& Model)
{
    TArray<FFFXActorHandle> Handles;

    uint16 ModelId = 0;
    if (!ResolveModel(Model, ModelId)) return Handles;

    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
    {
        if (Slots[Slot].ModelId == ModelId) Handles.Add(HandleFor(Slot));
    }
    return Handles;
}

bool UFFXActorHub::IsActorValid(const FFFXActorHandle& FfxActor) const
{
    if (!Slots.IsValidIndex(FfxActor.Slot)) return false;

    const FSlotOccupant& Occupant = Slots[FfxActor.Slot];
    return Occupant.Generation == FfxActor.Generation && Occupant.ModelId == FfxActor.ModelId;
}

UFFXActorHub::EPlacementResult UFFXActorHub::GetPlacement(const FFFXActorHandle& FfxActor, FFFXActorPlacementState& Placement)
{
    if (!IsActorValid(FfxActor)) return EPlacementResult::ActorGone;

    UFFXBridgeComponent* BridgeComponent = GetBridge();
    const uint32 FrameId = BridgeComponent ? BridgeComponent->GetFrameId() : 0;
    if (FrameId == 0 || !bChannelsOpen) return EPlacementResult::NoFrame;

    FFFXActorPlacement Raw;
    switch (PlacementChannel.TryGet(FrameId, FfxActor.Slot, Raw))
    {
    case FFXActorPlacementChannel::EResult::FrameMissing: return EPlacementResult::FrameMissing;
    case FFXActorPlacementChannel::EResult::SlotMissing:  return EPlacementResult::ActorGone;
    case FFXActorPlacementChannel::EResult::Found:        break;
    }

    if (!Raw.bEnabled || Raw.ModelId != FfxActor.ModelId) return EPlacementResult::ActorGone;

    Placement.Transform = ToUnreal(Raw.RenderMatrix);

    Placement.bDrawn  = Raw.bDrawn;
    Placement.FrameId = FrameId;
    return EPlacementResult::Found;
}

bool UFFXActorHub::TryGetClipStart(const FFFXActorHandle& FfxActor, FFFXActorClipStart& Start) const
{
    return IsActorValid(FfxActor) && bChannelsOpen
        && AnimationChannel.ReadSlot(FfxActor.Slot, Start) && Start.ModelId == FfxActor.ModelId;
}

int64 UFFXActorHub::GetTick() const
{
    return bChannelsOpen ? AnimationChannel.ReadTick() : 0;
}

TSharedPtr<FFFXMotionClipLibrary> UFFXActorHub::GetMotionLibrary(uint16 ModelId)
{
    return HasMotion(ModelId) ? Motion->GetMotionLibrary(ModelId) : nullptr;
}

TSharedPtr<const FFFXCharacterSource> UFFXActorHub::GetCharacterSource(uint16 ModelId, const UFFXSkeletonProfile& Profile)
{
    return HasMotion(ModelId) ? Motion->GetCharacterSource(ModelId, Profile) : nullptr;
}

bool UFFXActorHub::HasMotion(uint16 ModelId)
{
    if (bChannelsOpen) return true;

    Fail(FString::Printf(TEXT("no animations for %s: not connected to FFX"), *FFXModelPath::Describe(ModelId)));
    return false;
}

TSharedPtr<FFFXActorPoseSource> UFFXActorHub::MakePoseSource(const FFFXActorHandle& FfxActor, const UFFXSkeletonProfile& Profile)
{
    if (!IsActorValid(FfxActor))
    {
        Fail(TEXT("MakePoseSource was given an FFX actor that's gone"));
        return nullptr;
    }

    const TSharedPtr<const FFFXCharacterSource> Source = GetCharacterSource(FfxActor.ModelId, Profile);
    if (!Source) return nullptr;

    TSharedPtr<FFFXActorClipFeed>& Feed = Slots[FfxActor.Slot].ClipFeed;
    if (!Feed) Feed = MakeShared<FFFXActorClipFeed>(*this, FfxActor, Source->Library.ToSharedRef());

    return MakeShared<FFFXActorPoseSource>(Source->SourceMesh, Source->PoseMapper.ToSharedRef(),
                                           [SharedFeed = Feed.ToSharedRef()]() -> const FFFXActorClipPose& { return SharedFeed->CurrentPose(); });
}

UFFXBridgeComponent* UFFXActorHub::GetBridge()
{
    if (UFFXBridgeComponent* Cached = Bridge.Get()) return Cached;

    for (TObjectIterator<UFFXBridgeComponent> It; It; ++It)
    {
        if (It->GetWorld() != GetWorld()) continue;

        Bridge = *It;
        return *It;
    }
    return nullptr;
}

bool UFFXActorHub::EnsureChannels()
{
    if (bChannelsOpen) return true;
    if (bChannelsFailed) return false;

    Motion = MakeShared<FFFXActorMotionCache>();
    bChannelsOpen = PlacementChannel.Open() && AnimationChannel.Open() && Motion->Open();
    if (!bChannelsOpen)
    {
        bChannelsFailed = true;
        UE_LOG(LogTemp, Error, TEXT("[actor-hub] can't connect to FFX's actors. Is FFX running with the current mod? Restart play to retry."));
    }
    return bChannelsOpen;
}

bool UFFXActorHub::IsReplaced(int32 Slot) const
{
    if (!Slots.IsValidIndex(Slot)) return false;
    for (const TWeakObjectPtr<AActor>& Spawned : Slots[Slot].Spawned)
    {
        if (Spawned.IsValid()) return true;
    }
    return false;
}

FTransform UFFXActorHub::ToUnreal(const FMatrix& RenderMatrix)
{
    // Bot: Component point -> FFX model point -> FFX render world -> Unreal world.
    return FTransform(FFXModelBasis::PointMatrix().Inverse() * RenderMatrix * FFXWorldTransform::PointMatrix());
}

void UFFXActorHub::Fail(const FString& Reason)
{
    if (ReportedFailures.Contains(Reason)) return;
    ReportedFailures.Add(Reason);
    UE_LOG(LogTemp, Error, TEXT("[actor-hub] %s"), *Reason);
}
