#include "ActorReplacement/FFXActorHub.h"

#include "ActorReplacement/FFXActorClipFeed.h"
#include "ActorReplacement/FFXActorMotionCache.h"
#include "ActorReplacement/FFXModelPath.h"
#include "CharacterAnimation/Pose/FFXActorPoseSource.h"
#include "CharacterAnimation/Pose/FFXWornClaws.h"
#include "CharacterAnimation/Skeleton/FFXModelBasis.h"
#include "Channels/FFXChannelSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FFXBridgeComponent.h"
#include "Levels/FFXLevelDirectorSubsystem.h"
#include "Realization/FFXRealizedActor.h"
#include "Replacement/FFXReplacementSubsystem.h"
#include "Replacement/FFXStandInRetirement.h"
#include "SceneCapture/FFXWorldTransform.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(FFXActorHub)

namespace
{
    const TCHAR* HubMissingFrameReason = TEXT("FFX's placements for the shown frame are missing; FFX actors stay put until they return");

    // Bot: The sweep heights are along FFX render space's y, which lands on Unreal's Z axis as a scaled world Z.
    FFFXActorLook ToUnrealLook(const FFFXActorLook& FfxLook)
    {
        static const double WorldZPerHeight = FFXWorldTransform::PointMatrix().TransformVector(FVector::UnitY()).Z;

        FFFXActorLook Look = FfxLook;
        Look.VertexColourHeightNow      = static_cast<float>(FfxLook.VertexColourHeightNow * WorldZPerHeight);
        Look.VertexColourHeightGradient = static_cast<float>(FfxLook.VertexColourHeightGradient * WorldZPerHeight);
        return Look;
    }
}

bool UFFXActorHub::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UFFXActorHub::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    UFFXChannelSubsystem& Channels = *Collection.InitializeDependency<UFFXChannelSubsystem>();
    Placements = Channels.ReceiveState<FFFXActorPlacements>(TEXT("ffx.actors"));
    Motion = MakeShared<FFFXActorMotionCache>(Channels);
    PreActorTickHandle = FWorldDelegates::OnWorldPreActorTick.AddUObject(this, &UFFXActorHub::OnWorldPreActorTick);
}

// Bot: For the next game played, as FFX keeps what it was last told. Not in Deinitialize, when the listeners' channels may be gone.
void UFFXActorHub::OnWorldEndPlay(UWorld& InWorld)
{
    UFFXReplacementSubsystem::Get().SetShownRealizedModels({});
    Super::OnWorldEndPlay(InWorld);
}

void UFFXActorHub::Deinitialize()
{
    FWorldDelegates::OnWorldPreActorTick.Remove(PreActorTickHandle);
    Super::Deinitialize();
}

void UFFXActorHub::OnWorldPreActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
    if (World != GetWorld()) return;

    OnFrameStart.Broadcast(ReadFrame());
}

bool UFFXActorHub::ReadFrame()
{
    const UFFXBridgeComponent* BridgeComponent = Bridge.Get(GetWorld());
    if (!BridgeComponent || !BridgeComponent->IsFrameFresh() || !EnsureChannels()) return false;

    FollowRoom();
    RefreshReplacementIndex();
    Motion->Sync();
    FollowChannels();

    const uint32 FrameId = BridgeComponent->GetFrameId();
    if (!ReadPlacements())
    {
        Fail(HubMissingFrameReason);
        return false;
    }
    PlacementFrameId = FrameId;
    FrameTick = AnimationChannel.ReadTick();
    AnimationChannel.ReadSlots(FrameClips);

    for (int32 Slot = FramePlacements.Actors.Num(); Slot < Slots.Num(); ++Slot) EndOccupancy(Slot);
    Slots.SetNum(FramePlacements.Actors.Num());

    for (int32 Slot = 0; Slot < FramePlacements.Actors.Num(); ++Slot)
    {
        const FFFXActorPlacement& Placement = FramePlacements.Actors[Slot];
        UpdateOccupant(Slot, Placement.bEnabled ? Placement.ModelId : INDEX_NONE, Placement);
    }
    PublishShownRealizedModels();
    return true;
}

bool UFFXActorHub::ReadPlacements()
{
    if (!Placements.TryGet(FramePlacements)) return false;

    for (int32 Slot = 0; Slot < FramePlacements.Actors.Num(); ++Slot)
    {
        FFFXActorPlacement& Placement = FramePlacements.Actors[Slot];
        const bool bKnownPoint = Placement.AttachedToSlot == INDEX_NONE || ensureMsgf(Placement.AttachedToPoint < FFXModelPoints::Count,
            TEXT("[actor-hub] FFX attaches slot %d to model point %u, past the %d points UE5 knows; it stays where FFX puts it"),
            Slot, Placement.AttachedToPoint, FFXModelPoints::Count);
        if (!bKnownPoint) Placement.AttachedToSlot = INDEX_NONE;
    }
    return true;
}

void UFFXActorHub::FollowChannels()
{
    if (AnimationChannel.Refresh() != FFXGenerationalSection::EChange::NewSession) return;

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
    Slots[Slot].StandIns.Reset();
    Slots[Slot].Spawned.Reset();
    Slots[Slot].Replacing.Reset();
    Slots[Slot].ClipFeed.Reset();

    for (auto It = Bindings.CreateIterator(); It; ++It)
    {
        if (It->Value.Slot == Slot) It.RemoveCurrent();
    }
}

void UFFXActorHub::FollowRoom()
{
    UFFXLevelDirectorSubsystem* LevelDirector = GetWorld()->GetSubsystem<UFFXLevelDirectorSubsystem>();
    const FString Now = LevelDirector ? LevelDirector->GetRoomName() : FString();
    if (Now.IsEmpty() || Now == Room) return;

    Room = Now;
    EndOccupanciesOfChangedModels();
}

void UFFXActorHub::RefreshReplacementIndex()
{
    const UFFXReplacementSubsystem& Replacements = UFFXReplacementSubsystem::Get();
    if (Replacements.GetRevision() == IndexedRevision) return;

    IndexedRevision = Replacements.GetRevision();
    StandInsByModel.Reset();
    ReplacedModels.Reset();
    IndexStandIns(Replacements.GetActorReplacements(), true);
    IndexStandIns(Replacements.GetActorAdditions(), false);
    EndOccupanciesOfChangedModels();
}

void UFFXActorHub::IndexStandIns(const TArray<FFFXActorStandIn>& StandIns, bool bReplaces)
{
    for (const FFFXActorStandIn& StandIn : StandIns)
    {
        uint16 ModelId = 0;
        if (!ResolveModel(StandIn.Model, ModelId)) continue;

        if (bReplaces) ReplacedModels.Add(ModelId);
        TArray<FModelStandIn>& Classes = StandInsByModel.FindOrAdd(ModelId);
        if (!StandIn.ReplacedBy.IsNull()) Classes.Add({ StandIn.ReplacedBy, bReplaces });
    }
}

TArray<UFFXActorHub::FModelStandIn> UFFXActorHub::StandInsOf(int32 ModelId) const
{
    TArray<FModelStandIn> StandIns = StandInsByModel.FindRef(static_cast<uint16>(ModelId));
    FString Model;
    if (FFXModelPath::ToPath(static_cast<uint16>(ModelId), Model) && UFFXReplacementSubsystem::Get().IsRealizedInRoom(Room, Model))
    {
        StandIns.Add({ AFFXRealizedActor::StaticClass(), false });
    }
    return StandIns;
}

void UFFXActorHub::EndOccupanciesOfChangedModels()
{
    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
    {
        const int32 ModelId = Slots[Slot].ModelId;
        if (ModelId == INDEX_NONE || Slots[Slot].StandIns == StandInsOf(ModelId)) continue;

        EndOccupancy(Slot);
        Slots[Slot].ModelId = INDEX_NONE;
    }
}

void UFFXActorHub::PublishShownRealizedModels() const
{
    TSet<FString> Shown;
    for (const FSlotOccupant& Occupant : Slots)
    {
        for (const TWeakObjectPtr<AActor>& Spawned : Occupant.Spawned)
        {
            const AFFXRealizedActor* Realized = Cast<AFFXRealizedActor>(Spawned.Get());
            FString Model;
            if (Realized && Realized->IsShown() && FFXModelPath::ToPath(static_cast<uint16>(Occupant.ModelId), Model)) Shown.Add(Model);
        }
    }
    UFFXReplacementSubsystem::Get().SetShownRealizedModels(Shown);
}

void UFFXActorHub::SpawnReplacements(int32 Slot, const FFFXActorPlacement& Placement)
{
    Slots[Slot].StandIns = StandInsOf(Slots[Slot].ModelId);

    const FTransform Initial = ToUnreal(Placement.RenderMatrix);

    for (const FModelStandIn& StandIn : Slots[Slot].StandIns)
    {
        UClass* ActorClass = StandIn.Class.LoadSynchronous();
        if (!ActorClass)
        {
            Fail(FString::Printf(TEXT("%s's stand-in %s doesn't load"), *FFXModelPath::Describe(static_cast<uint16>(Slots[Slot].ModelId)), *StandIn.Class.ToString()));
            continue;
        }
        UFFXReplacementSubsystem::Get().CheckLoadedStandIn(*ActorClass);

        AActor* Actor = GetWorld()->SpawnActorDeferred<AActor>(ActorClass, Initial, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
        Slots[Slot].Spawned.Add(Actor);
        if (StandIn.bReplaces) Slots[Slot].Replacing.Add(Actor);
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

FFFXActorHandle UFFXActorHub::OccupantHandle(int32 Slot) const
{
    if (!Slots.IsValidIndex(Slot) || Slots[Slot].ModelId == INDEX_NONE) return FFFXActorHandle();
    return HandleFor(Slot);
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

TArray<FFFXActorHandle> UFFXActorHub::GetActors() const
{
    TArray<FFFXActorHandle> Handles;
    for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
    {
        const FFFXActorHandle Occupant = OccupantHandle(Slot);
        if (Occupant.IsSet()) Handles.Add(Occupant);
    }
    return Handles;
}

bool UFFXActorHub::IsActorValid(const FFFXActorHandle& FfxActor) const
{
    if (!Slots.IsValidIndex(FfxActor.Slot)) return false;

    const FSlotOccupant& Occupant = Slots[FfxActor.Slot];
    return Occupant.Generation == FfxActor.Generation && Occupant.ModelId == FfxActor.ModelId;
}

bool UFFXActorHub::TryGetPlacement(const FFFXActorHandle& FfxActor, FFFXActorPlacementState& Placement) const
{
    if (!IsActorValid(FfxActor)) return false;

    const FFFXActorPlacement& Raw = FramePlacements.Actors[FfxActor.Slot];
    Placement.Transform       = ToUnreal(Raw.RenderMatrix);
    Placement.bDrawn          = Raw.bDrawn;
    Placement.Cloth           = Raw.Cloth;
    Placement.FrameId         = PlacementFrameId;
    Placement.AttachedTo      = OccupantHandle(Raw.AttachedToSlot);
    Placement.AttachedToPoint = static_cast<EFFXModelPoint>(Raw.AttachedToPoint);
    Placement.AttachedToJoint = Raw.AttachedToJoint;
    Placement.AttachedOffset  = FFXModelBasis::PointMatrix().TransformVector(Raw.AttachedOffset);
    Placement.Look            = ToUnrealLook(Raw.Look);
    return true;
}

TArray<FFFXActorHandle> UFFXActorHub::GetAttachedActors(const FFFXActorHandle& Holder) const
{
    TArray<FFFXActorHandle> Attached;
    if (!IsActorValid(Holder)) return Attached;

    for (int32 Slot = 0; Slot < FramePlacements.Actors.Num(); ++Slot)
    {
        const FFFXActorHandle Occupant = OccupantHandle(Slot);
        if (Occupant.IsSet() && FramePlacements.Actors[Slot].AttachedToSlot == Holder.Slot) Attached.Add(Occupant);
    }
    return Attached;
}

bool UFFXActorHub::TryGetClip(const FFFXActorHandle& FfxActor, FFFXActorClipRecord& Clip) const
{
    if (!IsActorValid(FfxActor) || !FrameClips.IsValidIndex(FfxActor.Slot)) return false;

    const FFFXActorClipRecord& Read = FrameClips[FfxActor.Slot];
    if (Read.Start.Version == 0 || Read.Start.ModelId != FfxActor.ModelId) return false;

    Clip = Read;
    return true;
}

bool UFFXActorHub::TryGetBabble(const FFFXActorHandle& FfxActor, FFFXActorBabble& Babble) const
{
    if (!IsActorValid(FfxActor) || !FrameClips.IsValidIndex(FfxActor.Slot)) return false;

    Babble = FrameClips[FfxActor.Slot].Babble;
    return true;
}

int64 UFFXActorHub::GetTick() const
{
    return FrameTick;
}

TSharedPtr<FFFXMotionClipLibrary> UFFXActorHub::GetMotionLibrary(uint16 ModelId)
{
    return HasMotion(ModelId) ? Motion->GetMotionLibrary(ModelId) : nullptr;
}

TSharedPtr<const FFFXCharacterSource> UFFXActorHub::GetCharacterSource(uint16 ModelId, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference)
{
    return HasMotion(ModelId) ? Motion->GetCharacterSource(ModelId, Profile, Reference) : nullptr;
}

bool UFFXActorHub::HasMotion(uint16 ModelId)
{
    if (bChannelsOpen) return true;

    Fail(FString::Printf(TEXT("no animations for %s: not connected to FFX"), *FFXModelPath::Describe(ModelId)));
    return false;
}

TSharedPtr<FFFXActorPoseSource> UFFXActorHub::MakePoseSource(const FFFXActorHandle& FfxActor, const UFFXSkeletonProfile& Profile, const FFFXReferenceStance& Reference)
{
    if (!IsActorValid(FfxActor))
    {
        Fail(TEXT("MakePoseSource was given an FFX actor that's gone"));
        return nullptr;
    }

    const TSharedPtr<const FFFXCharacterSource> Source = GetCharacterSource(FfxActor.ModelId, Profile, Reference);
    if (!Source) return nullptr;

    FFFXActorPoseSource::FWearerPose WearerPose;
    if (FFXWornClaws::IsClaws(FfxActor.ModelId))
    {
        WearerPose = [WeakHub = TWeakObjectPtr<UFFXActorHub>(this), FfxActor](FFFXActorClipPose& OutPose)
        {
            UFFXActorHub* Hub = WeakHub.Get();
            FFFXActorPlacementState Placement;
            return Hub && Hub->TryGetPlacement(FfxActor, Placement) && Placement.AttachedTo.IsSet() && Hub->TryGetClipPose(Placement.AttachedTo, OutPose);
        };
    }

    EnsureClipFeed(FfxActor, Source->Library.ToSharedRef());
    return MakeShared<FFFXActorPoseSource>(Source->SourceMesh, Source->PoseMapper.ToSharedRef(),
                                           [SharedFeed = Slots[FfxActor.Slot].ClipFeed.ToSharedRef()]() -> const FFFXActorClipPose& { return SharedFeed->CurrentPose(); },
                                           MoveTemp(WearerPose));
}

bool UFFXActorHub::SampleJointPose(const FFFXActorHandle& FfxActor, TArray<FTransform>& OutComponentPose)
{
    FFFXActorClipPose Pose;
    if (!TryGetClipPose(FfxActor, Pose)) return false;

    Pose.SampleJointPose(OutComponentPose);
    return true;
}

bool UFFXActorHub::TryGetClipPose(const FFFXActorHandle& FfxActor, FFFXActorClipPose& OutPose)
{
    if (!IsActorValid(FfxActor)) return false;

    const TSharedPtr<FFFXMotionClipLibrary> Library = GetMotionLibrary(FfxActor.ModelId);
    if (!Library) return false;

    OutPose = EnsureClipFeed(FfxActor, Library.ToSharedRef()).CurrentPose();
    return true;
}

FFFXActorClipFeed& UFFXActorHub::EnsureClipFeed(const FFFXActorHandle& FfxActor, TSharedRef<FFFXMotionClipLibrary> Library)
{
    TSharedPtr<FFFXActorClipFeed>& Feed = Slots[FfxActor.Slot].ClipFeed;
    if (!Feed) Feed = MakeShared<FFFXActorClipFeed>(*this, FfxActor, MoveTemp(Library));
    return *Feed;
}

bool UFFXActorHub::EnsureChannels()
{
    if (bChannelsOpen) return true;
    if (bChannelsFailed) return false;

    bChannelsOpen = AnimationChannel.Open();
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
    for (const TWeakObjectPtr<AActor>& Replacing : Slots[Slot].Replacing)
    {
        if (Replacing.IsValid()) return true;
    }
    return false;
}

TArray<AActor*> UFFXActorHub::GetReplacingActors(const FFFXActorHandle& FfxActor) const
{
    TArray<AActor*> Actors;
    if (!IsActorValid(FfxActor)) return Actors;

    for (const TWeakObjectPtr<AActor>& Replacing : Slots[FfxActor.Slot].Replacing)
    {
        if (AActor* Actor = Replacing.Get()) Actors.Add(Actor);
    }
    return Actors;
}

TArray<AActor*> UFFXActorHub::GetStandIns() const
{
    TArray<AActor*> Actors;
    for (const FSlotOccupant& Occupant : Slots)
    {
        for (const TWeakObjectPtr<AActor>& Spawned : Occupant.Spawned)
        {
            if (AActor* Actor = Spawned.Get()) Actors.Add(Actor);
        }
    }
    return Actors;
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
